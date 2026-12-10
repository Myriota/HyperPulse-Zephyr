# Myriota HyperPulse Demo Application

The **Demo Application** is a reference implementation designed to demonstrate
**temperature, battery voltage and location reporting** over Myriota’s
**HyperPulse NTN (Non-Terrestrial Network)**, on its own or in hybrid operation with terrestrial cellular networks.

> [!IMPORTANT]
> This sample application is for `reference` use only they are not production ready.

## Key Features

- Temperature and battery voltage monitoring
- GNSS-based location acquisition
- Configurable reporting interval (default: 24 messages per day)
- Shell interface for runtime configuration
- Persistent storage of settings in non-volatile memory
- Uplink queue management: message ids, sent notifications, deleting queued messages

## Operation

The application uses the device’s onboard GNSS receiver to obtain its current
location, alongside the internal temperature and battery voltage. These
values are then packaged into a message and scheduled for transmission. By
default, the application transmits **24 messages per day** (one per hour).

At start-up, the application waits for its first GNSS fix. If the fix times out, start-up continues without one.

Each message carries the time it was created. If the device has no valid time yet, from a GNSS fix or the TN network, the message is not sent.

Configuration parameters can be updated at runtime via the
**console shell interface**. All settings are saved in **non-volatile memory**,
ensuring they are preserved across device reboots.

## App Configuration

The application provides runtime configuration through the
**console shell interface**. Settings are stored in non-volatile memory,
ensuring they persist across device restarts.

### Period

Controls how often the application generates and transmits a message via
satellite. The value is specified in **seconds**. By default, the period is set
to **3600 seconds** (1 hour).

- **Commands:**
  - `cfg period` – Print the current period value
  - `cfg period <value>` – Set the period value

### GNSS Fix

This setting controls whether the application attempts a new **GNSS fix** when
populating a user message.

- If **enabled**, the device will attempt to acquire a fresh GNSS fix before sending each message.
- If **disabled** (default), the application will use the **last known location** instead of performing a new fix.
- If the fix fails, the message is sent with an invalid location (see [Message Payload Format](#message-payload-format)).

- **Commands:**
  - `cfg gnss_fix` – Display the current GNSS fix state (enabled/disabled)
  - `cfg gnss_fix <1|0>` – Enable (`1`) or disable (`0`) GNSS fix attempts for user messages

> [!IMPORTANT]
> Acquiring GNSS fixes consumes significant energy.
> Using frequent GNSS fixes (e.g., with a short reporting period) will **reduce battery life**.

### Network Mode

Selects which networks the HyperPulse library uses. The mode is applied immediately and the HyperPulse library is started in the saved mode after a reboot. By default, the mode is set to **ntn**. To make **hybrid** the default until a mode is saved, add `CONFIG_HYPERPULSE_SAMPLE_DEFAULT_MODE_HYBRID=y` to `prj.conf`, or build with `-DCONFIG_HYPERPULSE_SAMPLE_DEFAULT_MODE_HYBRID=y`.

- `disabled` – No network activity
- `ntn` – Non-Terrestrial Network only
- `hybrid` – Non-Terrestrial and Terrestrial Networks, with automatic network selection (beta)

A saved mode the library no longer supports, such as `tn` from an earlier version, is ignored and the default is used.

- **Commands:**
  - `cfg mode` – Print the current network mode
  - `cfg mode <disabled|ntn|hybrid>` – Set the network mode


## Uplink Queue Management

The demo queues one report every period, and the HyperPulse library sends queued reports when the satellite network is available.
During a long outage the queue fills up, and each new report overwrites the oldest queued one.
Reports still queued after 12 days expire.
So a queued report has not necessarily reached the cloud.

To show what happened to each report, the demo tracks it by the message id the library assigns:

- At start-up, it enables `#MSENT` notifications with `AT#MSENT=1`.
- It queues each report with `AT#MSEND` and logs the returned id with the report's sequence number.
- When `#MSENT` reports the outcome for that id, it logs the result: sent, deleted, overwritten or expired.

The demo only logs outcomes. A production application could use them to send overwritten or expired reports again, or to report less often.

`AT#MSEND`, `AT#MSENT` and `AT#MMSGQ`, including each `#MSENT` result, are documented in the [AT Command Reference Manual](https://docs.myriota.com/hyperpulse-lib/md_docs_2AT__commands.html).

The demo wraps these commands in [`modem.c`](src/modem.c) and handles `#MSENT` in [`modem_urc.c`](src/modem_urc.c).
This sketch shows how an application could use them:

```c
// Start-up: report the outcome of every queued message.
modem_enable_sent_notification();                       // AT#MSENT=1

// Queue a message and keep its id.
uint32_t msg_id;
modem_schedule_uplink_message(msg, msg_len, &msg_id);   // AT#MSEND=<len>,"<hex>" -> #MSEND: <msg_id>

// URC handler, for "#MSENT: <msg_id>,<result>".
modem_sent_result_t result;
modem_parse_sent_notification(response, &msg_id, &result);
switch (result) {
case MODEM_SENT_RESULT_SENT:
	// Delivered.
	break;
case MODEM_SENT_RESULT_OVERWRITTEN:
case MODEM_SENT_RESULT_EXPIRED:
	// Not sent: queue it again if it still matters.
	break;
case MODEM_SENT_RESULT_DELETED:
	// Deleted by the application: not sent.
	break;
default:
	// Removed while in flight: it may have been sent.
	break;
}

// Inspect and manage the queue.
uint32_t count;
modem_get_uplink_queue_count(&count);                   // AT#MSEND?  -> #MSEND: <count>
modem_delete_uplink_message(msg_id);                    // AT#MMSGQ=1,<msg_id>
modem_clear_uplink_queue();                             // AT#MMSGQ=0
```

> [!IMPORTANT]
> Keep URC handlers short: see `hyperpulse_lib_register_callbacks()` in the [API reference](https://docs.myriota.com/hyperpulse-lib/group__hyperpulse__lib__api__group.html).

The same operations are available from the console:

- **Commands:**
  - `queue count` – Print the number of messages waiting to be sent
  - `queue delete <msg_id>` – Delete a queued message
  - `queue clear` – Delete all queued messages


## Message Payload Format

| Bytes | Content | Type | Description |
| ----------- | ------- | ---- | ----------- |
| 0 - 3 | Sequence Number | uint32 | The sequence number of the message, i.e. message count. |
| 4 - 7 | Time | uint32 | The time the message was created in [Unix time](https://en.wikipedia.org/wiki/Unix_time) format (also called Epoch time). |
| 8 - 11 | Latitude | int32 | The latitude of the device scaled by `1e7`. For example a received latitude value of `-891234567` is actually `-89.1234567`. `-900000000` if the GNSS fix failed. |
| 12 - 15 | Longitude | int32 | The longitude of the device scaled by `1e7`. For example a received longitude value of `1386073300` is actually `138.6073300`. `1800000000` if the GNSS fix failed. |
| 16 - 17 | Altitude | int16 | The elevation of the device in meters. `-32768` if the GNSS fix failed. |
| 18 | Temperature | int8_t | Internal temperature in degrees celsius. |
| 19 - 20 | Battery Voltage | uint16 | Battery voltage in milli-volts. |

> [!IMPORTANT]
> Message data types are packed using little endian byte ordering.


## Programming

Programming instructions are in the [main README](../../README.md): see [Programming Devices](../../README.md#3-programming-devices) for Visual Studio Code or [Programming Devices](../../README.md#7-programming-devices) for the command line, then [Network Information](../../README.md#8-network-information) and [Modem Firmware](../../README.md#9-modem-firmware).

## Library Errors

The application logs every error the HyperPulse library reports. After a fatal error, the application resets the device to help it recover, but not within an hour of start-up, so that a fault that persists across resets does not reset the device continuously.

## Visual indicators on start-up

When deploying the device, it is important to verify the expected start-up sequence.
Observing the correct LED behavior ensures the device has initialized properly and is ready for operation in the field.

```mermaid
graph LR
    A[Power ON device] --> B[LED 1 blinks once]
    B --> C[LED 2 blinking]
    C --> D{Valid GNSS Fix ?}
    D -- No --> C
    D -- Yes --> E[LED 2 stops blinking]
    D -- Timed out --> E
    E --> F[LED 1 blinks twice indicating the application is ready]
```

> [!NOTE]
> The following table clarifies the LED assignments for different boards:
>
> | Board                    | LED1         | LED2         | Notes                               |
> | :----------------------- | :----------- | :----------- | :---------------------------------- |
> | Myriota HyperPulse DK    | Red LED      | Green LED    | Part of the RGB LED (nPM1300 chip)  |
