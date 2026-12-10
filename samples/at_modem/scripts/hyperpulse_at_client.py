#!/usr/bin/env python3
# -*- coding: utf-8 -*-
# Copyright (c) 2025-2026, Myriota Pty Ltd, All Rights Reserved
# SPDX-License-Identifier: BSD-3-Clause-Attribution
#
# This file is licensed under the BSD with attribution  (the "License"); you
# may not use these files except in compliance with the License.
#
# You may obtain a copy of the License here:
# LICENSE-BSD-3-Clause-Attribution.txt and at
# https://spdx.org/licenses/BSD-3-Clause-Attribution.html
#
# See the License for the specific language governing permissions and
# limitations under the License.

import argparse
import sys
import logging
import time
import re
import string
import threading
import serial.tools.list_ports
from datetime import datetime
from queue import Queue

VERSION = "0.2"


AT_CMD_MSEND = 'AT#MSEND={},"{}"\r'
AT_CMD_MRECV_ENABLE = "AT#MRECV=1\r"
AT_CMD_MRECV_DISABLE = "AT#MRECV=0\r"
AT_CMD_MSENT_ENABLE = "AT#MSENT=1\r"
AT_CMD_MSENT_DISABLE = "AT#MSENT=0\r"
AT_QUERY_MSWVERSION = "AT#MSWVERSION\r"
AT_CMD_MMSGQ_CLEAR = "AT#MMSGQ=0\r"
AT_CMD_MMSGQ_DELETE = "AT#MMSGQ=1,{}\r"
AT_RESPONSE_PATTERN_OK = r"(OK)"
AT_RESPONSE_PATTERN_MRECV = r"#MRECV: (\d+),\"([\da-fA-F]+)\""
# The queued message id after AT#MSEND=. The AT#MSEND? pending count has the same form,
# but is only sent in AT passthrough mode, where this pattern is not used.
AT_RESPONSE_PATTERN_MSEND = r"#MSEND: (\d+)"
AT_RESPONSE_PATTERN_MSWVERSION = r"#MSWVERSION: \"([^\"]+)\",\"[^\"]*\""
AT_RESPONSE_PATTERN_MERROR = r"#MERROR: (\d+)"
AT_RESPONSE_PATTERN_MSENT = r"#MSENT: (\d+),(\d+)"
# Outcome of a queued message, as reported by #MSENT
MSENT_RESULTS = {
    0: "sent",
    1: "deleted, not transmitted",
    2: "deleted while in flight",
    3: "overwritten because the queue was full, not transmitted",
    4: "overwritten while in flight",
    5: "expired in the queue, not transmitted",
}
# Library error codes from this value up are fatal
LIB_ERROR_FATAL = 1000


class Timeout(int):
    def __new__(self, *args, **kwargs):
        return super(Timeout, self).__new__(self, *args, **kwargs)


TIMEOUT_NONE = Timeout()

# The device processes one command at a time and drops input received meanwhile. A command
# can take seconds, for example about 15 s straight after AT#MMODE changes the mode, so
# wait well beyond that for the final result.
DEFAULT_AT_TIMEOUT_S = 30
# How long a timed-out command keeps the line, so a late response to it is not taken as
# the next command's, and nothing is sent while the device may still be processing it
ABANDONED_CMD_RESYNC_S = 60


class MyriotaHyperPulseAT:
    def __init__(self, port: str, baudrate: int):
        self.logger = logging.getLogger(self.__class__.__name__)
        self.ser = None
        self.port = port
        self.baudrate = baudrate

        self.at_passthrough_mode = False

        self.is_active = False
        self.tx_lock = threading.Lock()
        # Set when the command in flight completes; cmd_ok holds whether it returned OK
        self.cmd_done = threading.Event()
        self.cmd_ok = False
        # One command at a time, so cmd_done and cmd_ok belong to a single caller
        self.cmd_lock = threading.Lock()
        # A command that timed out keeps tx_lock until its late response arrives or the
        # read loop frees the line after the resync window. Writes to these and to the
        # completion above take cmd_state_lock. cmd_abandoned may be read without it to
        # poll; code that changes this state checks it again under the lock.
        self.cmd_state_lock = threading.Lock()
        self.cmd_abandoned = False
        self.cmd_abandoned_at = 0.0
        self.tx_queue = Queue()
        self.rx_queue = Queue()

        self.send_thread = threading.Thread(target=self._sendloop, args=(), daemon=True)
        self.read_thread = threading.Thread(target=self._readloop, args=(), daemon=True)

    def __enter__(self):
        self.open()
        return self

    def __exit__(self, exception_type, exception_value, exception_traceback):
        self.close()

    def open(self):
        if self.is_active:
            raise RuntimeError("Myriota HyperPulse client already open")
        self.is_active = True

        self.logger.debug(f"Opening serial port {self.port} {self.baudrate}")
        self.ser = serial.Serial(port=self.port, baudrate=self.baudrate, timeout=0)
        self.send_thread.start()
        self.read_thread.start()

    def close(self, flush_tx_queue=True):
        if flush_tx_queue:
            # Do not wait for a late response to a timed-out command
            while not self.tx_queue.empty() or (
                self.tx_lock.locked() and not self.cmd_abandoned
            ):
                time.sleep(0.01)
        self.is_active = False
        self.send_thread.join()
        self.read_thread.join()
        if self.ser and self.ser.is_open:
            self.ser.close()

    def _at_command(self, cmd: str, timeout_s: float = DEFAULT_AT_TIMEOUT_S) -> bool:
        """Send an AT command and wait for its final response. Return True on OK."""
        with self.cmd_lock:
            # Let the command in flight finish first, so its OK is not taken for this one
            deadline = time.perf_counter() + timeout_s
            while not self.tx_queue.empty() or self.tx_lock.locked():
                with self.cmd_state_lock:
                    if self.cmd_abandoned:
                        # The read loop frees the line once the resync window passes
                        resync_at = self.cmd_abandoned_at + ABANDONED_CMD_RESYNC_S
                        deadline = max(deadline, resync_at + timeout_s)
                if time.perf_counter() > deadline:
                    raise TimeoutError(
                        f"previous command still in flight, {cmd.strip()} not sent"
                    )
                time.sleep(0.01)

            self.cmd_done.clear()
            self.tx_queue.put(cmd)
            if not self.cmd_done.wait(timeout_s):
                with self.cmd_state_lock:
                    if not self.cmd_done.is_set():
                        # Keep tx_lock, so no other command is sent while this one's
                        # response may still arrive. The read loop drops that response,
                        # or frees the line after the resync window.
                        self.cmd_abandoned = True
                        self.cmd_abandoned_at = time.perf_counter()
                        raise TimeoutError(f"no response to {cmd.strip()}")
            return self.cmd_ok

    def _resync_abandoned_command(self) -> None:
        """Free the line held by a timed-out command once the resync window passes."""
        if not self.cmd_abandoned:
            return
        with self.cmd_state_lock:
            resync_at = self.cmd_abandoned_at + ABANDONED_CMD_RESYNC_S
            if self.cmd_abandoned and time.perf_counter() >= resync_at:
                self.logger.debug("No late response to the timed-out command")
                self.cmd_abandoned = False
                if self.tx_lock.locked():
                    self.tx_lock.release()

    def _at_query(self, query, timeout_s=TIMEOUT_NONE) -> str:
        self.tx_queue.put(query)
        return self.get_response(timeout_s)

    def _sendloop(self):
        while self.is_active:
            if not self.tx_queue.empty():
                # Wait for the line in steps, so close() can stop this thread while a
                # timed-out command still holds it
                if not self.tx_lock.acquire(timeout=0.1):
                    continue
                try:
                    next = self.tx_queue.get()
                    self.logger.debug(f"TX: {next}")

                    # ensure cmd ends with \r
                    if "\r" not in next:
                        next = f"{next}\r"

                    self.ser.write(next.encode("UTF-8"))
                except Exception as e:
                    self.logger.debug(f"Serial write failure: {e}")
            else:
                time.sleep(0.01)

    def _readloop(self):
        response = ""
        while self.is_active:
            # Free a line held by a timed-out command here, independent of any caller, so
            # nothing waiting for the line blocks on it forever
            self._resync_abandoned_command()
            try:
                response += self.ser.readline().decode("UTF-8")
            except UnicodeDecodeError as e:
                self.logger.debug(f"Serial decode failure: {e}: {response}")
            except Exception as e:
                self.logger.debug(f"Serial read failure: {e}")

            if "\r" not in response:
                continue

            response = response.strip()
            if not response:
                continue

            self.logger.debug(f"RX: {response.strip()}")

            queue_response = False
            # Only a final result line ends a command, not a URC such as #MERROR
            is_error = response == "ERROR" or response.startswith("+CME ERROR")
            if (is_error or "OK" == response) and self.tx_lock.locked():
                with self.cmd_state_lock:
                    if self.cmd_abandoned:
                        # Late response to a command that timed out: not the next command's
                        self.logger.debug(
                            f"Dropped late response to a timed-out command: {response}"
                        )
                        self.cmd_abandoned = False
                    else:
                        self.logger.debug(
                            "Command failed" if is_error else "Command completed"
                        )
                        self.cmd_ok = not is_error
                        self.cmd_done.set()
                    # The resync may have freed the line meanwhile
                    if self.tx_lock.locked():
                        self.tx_lock.release()
            else:
                queue_response = True

            if queue_response or self.is_at_passthrough():
                self.rx_queue.put(response)

            response = ""

    def set_at_passthrough(self, enabled: bool) -> None:
        # wait for queued tx data to complete
        while not self.tx_queue.empty():
            time.sleep(0.01)
        # wait for any currently executing AT command to complete
        self.tx_lock.acquire()
        self.at_passthrough_mode = enabled
        self.tx_lock.release()

    def is_at_passthrough(self) -> bool:
        return self.at_passthrough_mode

    def get_response(self, timeout_s: Timeout = 0) -> str:
        response = ""

        if timeout_s is TIMEOUT_NONE:
            is_expired = lambda: False
        else:
            t_timeout = time.perf_counter() + timeout_s
            is_expired = lambda: time.perf_counter() > t_timeout

        while not is_expired():
            if not self.rx_queue.empty() and not self.tx_lock.locked():
                break
            time.sleep(0.01)

        if not self.rx_queue.empty():
            response += self.rx_queue.get()

        return response

    def query_version(self) -> str:
        self.logger.debug("Querying library version")
        ver_response = self._at_query(
            query=AT_QUERY_MSWVERSION,
            timeout_s=DEFAULT_AT_TIMEOUT_S,
        )
        re_match = re.findall(AT_RESPONSE_PATTERN_MSWVERSION, ver_response)
        if re_match:
            ver = re_match[0]
            self.logger.debug(f"Myriota HyperPulse library software version: {ver}")
            return ver
        else:
            raise ValueError(f"invalid data: {ver_response}")

    def send_message(self, message_string: str) -> None:
        if not all(char in string.hexdigits for char in message_string):
            raise ValueError("message contains non hex characters")
        if len(message_string) % 2 != 0:
            raise ValueError("message contains incomplete byte")

        len_bytes = int(len(message_string) / 2)
        self.logger.debug(f"Sending message: {message_string} ({len_bytes})")

        send_cmd = AT_CMD_MSEND.format(len_bytes, message_string)
        if not self._at_command(send_cmd):
            raise RuntimeError("device rejected the message")

    def enable_downlink_notifications(self, enabled: bool) -> None:
        """Turn downlink message notifications (#MRECV) on or off.

        The setting stays on the device after the client exits.
        """
        self.logger.debug(
            "%s downlink notifications" % ("Enabling" if enabled else "Disabling")
        )
        cmd = AT_CMD_MRECV_ENABLE if enabled else AT_CMD_MRECV_DISABLE
        if not self._at_command(cmd):
            raise RuntimeError(f"device rejected {cmd.strip()}")

    def enable_send_notifications(self, enabled: bool) -> None:
        """Turn send result notifications (#MSENT) on or off.

        The setting stays on the device after the client exits, until the device resets.
        """
        self.logger.debug(
            "%s send result notifications" % ("Enabling" if enabled else "Disabling")
        )
        cmd = AT_CMD_MSENT_ENABLE if enabled else AT_CMD_MSENT_DISABLE
        if not self._at_command(cmd):
            raise RuntimeError(f"device rejected {cmd.strip()}")

    def clear_uplink_queue(self) -> None:
        """Remove all messages from the uplink queue, including any in flight."""
        self.logger.debug("Clearing the uplink message queue")
        if not self._at_command(AT_CMD_MMSGQ_CLEAR):
            raise RuntimeError("device rejected the uplink queue clear")

    def delete_uplink_message(self, msg_id: int) -> None:
        """Remove the message with msg_id, as returned by AT#MSEND, from the uplink queue."""
        if not 0 <= msg_id <= 0xFFFFFFFF:
            raise ValueError(f"invalid message id {msg_id}")
        self.logger.debug(f"Deleting message {msg_id} from the uplink queue")
        if not self._at_command(AT_CMD_MMSGQ_DELETE.format(msg_id)):
            raise RuntimeError(
                f"message {msg_id} is not in the uplink queue or was already sent"
            )

    def send_at_cmd(self, at_cmd_passthrough: str) -> None:
        self.tx_queue.put(at_cmd_passthrough)


class MyriotaHyperPulseConsole:
    def __init__(self, myriota: MyriotaHyperPulseAT, logger: logging.Logger):
        self.myriota = myriota
        self.logger = logger

    def enable_at_passthrough(self, enable: bool) -> None:
        self.logger.debug("%s AT passthrough" % "Enabling" if enable else "Disabling")
        self.myriota.set_at_passthrough(enable)

    def run(self) -> None:
        # rx print thread
        recv_thread = threading.Thread(
            target=self._recv_stdout_loop, args=(), daemon=True
        )
        recv_thread.start()

        # tx/stdin on main thread
        self._send_stdin_loop()

    def _send_stdin_loop(self) -> None:
        while True:
            try:
                data = input().strip()
                if data == "@":
                    enter_exit = (
                        "Exiting" if self.myriota.is_at_passthrough() else "Entering"
                    )
                    self.logger.info(f"{enter_exit} AT passthrough mode")
                    self.myriota.set_at_passthrough(
                        not self.myriota.is_at_passthrough()
                    )
                    continue

                if data:
                    if self.myriota.is_at_passthrough():
                        self.logger.info(f"Passing AT command {data}")
                        self.myriota.send_at_cmd(data)
                    elif data == "clear":
                        self.myriota.clear_uplink_queue()
                        self.logger.info("Uplink queue cleared")
                    elif data == "delete" or data.startswith("delete "):
                        arg = data[len("delete") :].strip()
                        if not arg.isdigit():
                            self.logger.error("usage: delete <msg_id>")
                            continue
                        msg_id = int(arg)
                        self.myriota.delete_uplink_message(msg_id)
                        self.logger.info(
                            f"Message {msg_id} deleted from the uplink queue"
                        )
                    else:
                        self.logger.info(f"Sending message {data}")
                        self.myriota.send_message(data)
            except ValueError as e:
                self.logger.error(f"invalid input: {e}")
            except RuntimeError as e:
                self.logger.error(f"command failed: {e}")
            except TimeoutError as e:
                self.logger.error(f"device did not acknowledge the command: {e}")
            except EOFError as e:
                break
            except KeyboardInterrupt:
                self.logger.info("Quitting")
                break  # graceful Ctrl-C exit

    def _recv_stdout_loop(self) -> None:
        while True:
            try:
                recv_raw = self.myriota.get_response(timeout_s=0)
                if self.myriota.is_at_passthrough():
                    if recv_raw:
                        print(recv_raw)
                else:
                    # Report the id of each queued message, so it can be deleted
                    msend_match = re.findall(AT_RESPONSE_PATTERN_MSEND, recv_raw)
                    if msend_match:
                        print(f"Message queued with id {msend_match[0]}")
                    # Report the outcome of each queued message
                    for msg_id, result in re.findall(
                        AT_RESPONSE_PATTERN_MSENT, recv_raw
                    ):
                        outcome = MSENT_RESULTS.get(int(result), f"result {result}")
                        print(f"Message {msg_id} {outcome}")
                    # Report library errors. The library attempts to recover by itself,
                    # so only report them
                    for code in re.findall(AT_RESPONSE_PATTERN_MERROR, recv_raw):
                        fatal = int(code) >= LIB_ERROR_FATAL
                        severity = "fatal" if fatal else "non-fatal"
                        print(f"HyperPulse library {severity} error {code}")
                    # Display downlink notifications
                    re_match = re.findall(AT_RESPONSE_PATTERN_MRECV, recv_raw)
                    if re_match:
                        msg_len = int(re_match[0][0])
                        msg_str = re_match[0][1]
                        msg_str_bytes = len(msg_str) / 2
                        if msg_len == msg_str_bytes:
                            print(msg_str)
                        else:
                            print(
                                f"Received downlink message of length {msg_len} but only received {int(msg_str_bytes)} bytes: {msg_str}"
                            )
            except TimeoutError:
                pass
            finally:
                time.sleep(0.01)


def run_main(argv):
    parser = argparse.ArgumentParser(
        description="Myriota HyperPulse™ Message tool",
        formatter_class=argparse.ArgumentDefaultsHelpFormatter,
    )

    all_ports = [p.device for p in serial.tools.list_ports.comports()]
    default_port = all_ports[-1] if all_ports else None

    current_time = datetime.now().strftime("%Y-%m-%d_%H-%M-%S")
    default_log_filename = "hyperpulse_messages_" + current_time + ".log"

    parser.add_argument("-p", "--port", default=default_port, help="port name")
    parser.add_argument("-b", "--baudrate", type=int, default=115200, help="baud rate")
    log_options = parser.add_mutually_exclusive_group()
    log_options.add_argument(
        "-l",
        "--log",
        default=default_log_filename,
        metavar="FILENAME",
        help="log the AT traffic and the client's messages to FILENAME",
    )
    log_options.add_argument(
        "--skip-log", action="store_true", help="do not write a log file"
    )
    parser.add_argument(
        "-v", "--version", action="store_true", help="Prints script version"
    )
    one_shot = parser.add_mutually_exclusive_group()
    one_shot.add_argument(
        "--query-version",
        action="store_true",
        help="Queries the Myriota HyperPulse™ library software version",
    )
    one_shot.add_argument(
        "--clear-queue",
        action="store_true",
        help="Removes all messages from the uplink queue, including any in flight",
    )
    one_shot.add_argument(
        "--delete-message",
        type=int,
        metavar="MSG_ID",
        help="Removes the message with MSG_ID, as reported when it was queued, from the uplink queue",
    )
    parser.add_argument(
        "-a",
        "--at-passthrough",
        default=False,
        action="store_true",
        help="Begin in AT passthrough mode. Enter @ to enter AT mode interactively.",
    )

    args = parser.parse_args(argv)

    if args.version:
        print(f"Myriota HyperPulse™ Message Scheduler tool v{VERSION}")
        return

    if args.port is None:
        parser.error("no serial port found, give the port with -p")
    if not args.skip_log and not args.log:
        parser.error("--log needs a file name")

    # The client's messages always go to stderr; unless --skip-log is given,
    # everything, including the AT traffic, also goes to the log file
    logging.Formatter.default_msec_format = "%s.%03d"
    logger = logging.getLogger(__name__)
    logger.setLevel(logging.INFO if args.skip_log else logging.DEBUG)
    logging_handler = logging.StreamHandler(sys.stderr)
    logging_handler.setLevel(logging.INFO)
    logging_handler.setFormatter(
        logging.Formatter("[%(asctime)s %(levelname)s %(name)s] %(message)s")
    )
    logger.addHandler(logging_handler)
    if not args.skip_log:
        try:
            logging.basicConfig(
                filename=args.log,
                filemode="a",
                format="[%(asctime)s] %(levelname)s [%(name)s.%(funcName)s:%(lineno)d] %(message)s",
                level=logging.DEBUG,
            )
        except OSError as e:
            parser.error(f"cannot open the log file: {e}")
        logger.info(f"Logging to {args.log}")

    hyper_pulse = MyriotaHyperPulseAT(port=args.port, baudrate=args.baudrate)
    try:
        hyper_pulse.open()
    # ValueError: a baud rate the port does not support
    except (serial.SerialException, ValueError) as e:
        logger.error(f"Failed to open the serial port: {e}")
        sys.exit(1)

    try:
        if args.query_version:
            try:
                print(hyper_pulse.query_version())
            # A URC, such as #MERROR, can arrive in place of the version
            except (TimeoutError, ValueError) as e:
                logger.error(f"Failed to query HyperPulse version: {e}")
                sys.exit(1)
        elif args.clear_queue:
            try:
                hyper_pulse.clear_uplink_queue()
                print("Uplink queue cleared")
            except (TimeoutError, RuntimeError) as e:
                logger.error(f"Failed to clear the uplink queue: {e}")
                sys.exit(1)
        elif args.delete_message is not None:
            try:
                hyper_pulse.delete_uplink_message(args.delete_message)
                print(f"Message {args.delete_message} deleted from the uplink queue")
            except (TimeoutError, RuntimeError, ValueError) as e:
                logger.error(f"Failed to delete message {args.delete_message}: {e}")
                sys.exit(1)
        else:
            try:
                hyper_pulse.enable_downlink_notifications(True)
                hyper_pulse.enable_send_notifications(True)
            except (TimeoutError, RuntimeError) as e:
                logger.error(f"Failed to enable notifications: {e}")
                sys.exit(1)

            myriota_console = MyriotaHyperPulseConsole(
                myriota=hyper_pulse, logger=logger
            )
            myriota_console.enable_at_passthrough(args.at_passthrough)
            myriota_console.run()

    finally:
        hyper_pulse.close()


if __name__ == "__main__":
    run_main(sys.argv[1:])
