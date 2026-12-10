# Myriota HyperPulse AT Modem Application

## Overview

The AT Modem application can be used to emulate a stand-alone modem.
The application accepts both the modem-specific AT commands and proprietary AT commands.
By default it starts the HyperPulse library in satellite-only (`ntn`) mode. Change the mode with the `AT#MMODE` command, for example `AT#MMODE=3` for hybrid mode.
To start in hybrid mode instead, add `CONFIG_HYPERPULSE_SAMPLE_DEFAULT_MODE_HYBRID=y` to `prj.conf`, or build with `-DCONFIG_HYPERPULSE_SAMPLE_DEFAULT_MODE_HYBRID=y`.

> [!IMPORTANT]
> This sample application is for `reference` use only they are not production ready.


- The AT commands are documented in the following guides:

    - Modem-specific AT commands - [nRF91x1 AT Commands Reference Guide](https://docs.nordicsemi.com/bundle/ref_at_commands_nrf91x1/page/REF/at_commands/intro_nrf91x1.html)

    - Nordic Proprietary AT commands

    - Myriota Proprietary AT commands

## Programming

Programming instructions are in the [main README](../../README.md): see [Programming Devices](../../README.md#3-programming-devices) for Visual Studio Code or [Programming Devices](../../README.md#7-programming-devices) for the command line, then [Network Information](../../README.md#8-network-information) and [Modem Firmware](../../README.md#9-modem-firmware).

## Configuration

The AT interface UART can be configured in the devicetree using the `modem,at-host-uart` property.
For example:

```
   / {
      chosen {
         modem,at-host-uart = &uart0;
      };
   };
```

> [!IMPORTANT]
> All AT commands sent to the HyperPulse AT Host **must** end with a Carriage Return (`<CR>`).
> A Line Feed (`<LF>`) may optionally follow the Carriage Return.
> A Carriage Return always ends a line that is not an AT command for the modem, also inside a quoted string, so a HyperPulse command (`AT#M`) with an unclosed quote, or a line that is only a quote, returns `ERROR`.
> AT commands for the modem keep a quoted string that spans lines: a Carriage Return inside their quotes does not end them.
> A modem command with a stray quote therefore waits for its closing quote, and the AT port gives no response until one arrives or the device is reset.
> A command can be at most 599 bytes long, including the line endings inside a multi-line quoted string.
> A modem command whose quoted string goes past the limit loses its closing quote, and the AT port gives no response until the device is reset.

## Usage

Only one command is processed at a time, and a command can take several seconds.
Send the next command only after the final result of the previous one: `OK`, `ERROR` or `+CME ERROR: <n>`.
Input received while a command is processing is dropped, with no response.
Dropping stops at the first Carriage Return, also inside a quoted string, so the lines after it of a dropped multi-line command are read as new commands.
Unsolicited notifications, such as `#MSENT`, can arrive before the final result.

After a reset, the application turns downlink notifications (`#MRECV`) back on, but send result (`#MSENT`) and time (`#MTIME`) notifications are off until the host enables them again.
Queued uplink messages survive a warm reset, so send `AT#MSENT=1` after `Ready` to receive their results.

Settings made with `AT#M` commands, such as the mode (`AT#MMODE`), the location source (`AT#MLOCSRC`), and the time and location set by the host, are not saved.
After a reset or power loss the application starts from its build defaults, so send them again after `Ready`.

> [!IMPORTANT]
> For the nRF9151 DK, this application will provide two COM ports, where one will
> be used for application logging and the other as the AT command interface.

> [!IMPORTANT]
> For the HyperPulse Developer Kit (Circuit Dojo), the USB connection on the board
> will provide the AT command interface. To view the logging output
> use the external pin P0.24 (UART_TX). The logging UART does not receive.

## Library Errors

The application forwards each error the HyperPulse library reports to the host as an unsolicited result code:

```
#MERROR: <error>
```

- `<error>`: the library error code.
  - 0–999: non-fatal errors.
  - 1000: modem fatal error.
  - 1001: SIM fatal error.
  - 1002: network fatal error.

New codes may be added: handle an unknown code by its range.

The library keeps running and attempts to recover by itself after an error, so a single error needs no action.
The host may reset the device if fatal errors keep repeating.
