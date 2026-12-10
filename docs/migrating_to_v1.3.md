# Migrating from v1.1.2 to v1.3.0

This guide lists the changes an application built on HyperPulse SDK v1.1.2 needs to run on v1.3.0.
For everything that is new, see the [CHANGELOG](../CHANGELOG.md).

Contents:
- [nRF Connect SDK](#nrf-connect-sdk)
- [Library initialisation](#library-initialisation)
- [Unsolicited responses and errors](#unsolicited-responses-and-errors)
- [AT commands](#at-commands)
- [Modem antenna settings](#modem-antenna-settings)
- [Board revisions](#board-revisions)
- [Applications outside the module](#applications-outside-the-module)
- [Modem firmware](#modem-firmware)

## nRF Connect SDK

v1.3.0 requires nRF Connect SDK v3.2.0. v1.1.2 used v3.0.2.
Install the v3.2.0 SDK and toolchain as described in the [README](../README.md), and see Nordic's migration notes for changes between v3.0 and v3.2 that affect the rest of your application.

## Library initialisation

`hyperpulse_lib_init()` now takes a configuration: the network mode to start in and the board's antenna switch.

Before:

```c
int err = hyperpulse_lib_init();
```

After:

```c
#include "hyperpulse_antenna_config.h"
#include "hyperpulse_lib.h"

const hyperpulse_lib_config_t config = {
	.size = sizeof(hyperpulse_lib_config_t),
	.mode = HYPERPULSE_LIB_MODE_NTN,
	.antenna = HYPERPULSE_ANTENNA_CONFIG,
};
int err = hyperpulse_lib_init(&config);
```

- `.size` must be `sizeof(hyperpulse_lib_config_t)`, or `hyperpulse_lib_init()` fails.
- `.mode` is `HYPERPULSE_LIB_MODE_NTN` for satellite only, as in v1.1.2, or `HYPERPULSE_LIB_MODE_HYBRID` for satellite and terrestrial networks.
- `.antenna` describes the board's antenna switch. `HYPERPULSE_ANTENNA_CONFIG` reads it from the devicetree, and is `NULL` on a board without one. See [Antenna Switch](./integration_notes.md#antenna-switch) for custom hardware.

If your application leaves `CONFIG_HYPERPULSE_AUTO_LIB_INIT` enabled, the module initialises the library for you, in `HYPERPULSE_LIB_MODE_NTN` with the board's antenna switch, and no change is needed.
To choose the mode, set `CONFIG_HYPERPULSE_AUTO_LIB_INIT=n` and call `hyperpulse_lib_init()` yourself, as the sample applications do.

## Unsolicited responses and errors

In v1.1.2 the application received unsolicited responses by defining `hyperpulse_lib_unsolicited_at_response_app_handler()`.
That function is removed in v1.3.0, and the library never calls it.

> [!WARNING]
> An application that still defines `hyperpulse_lib_unsolicited_at_response_app_handler()` builds without an error, but receives no unsolicited responses: no `#MSENT`, `#MRECV` or other notifications.
> Remove the function and register its body as a callback.

Register callbacks after initialising the library:

```c
static void notification_handler(const char *const response)
{
	// Same body as hyperpulse_lib_unsolicited_at_response_app_handler() in v1.1.2
}

static void error_handler(const hyperpulse_lib_error_t error)
{
	// HYPERPULSE_LIB_ERROR_FATAL, _FATAL_SIM or _FATAL_NETWORK
}

const hyperpulse_lib_callbacks_t callbacks = {
	.size = sizeof(hyperpulse_lib_callbacks_t),
	.notification = notification_handler,
	.error = error_handler,
};
int err = hyperpulse_lib_register_callbacks(&callbacks);
```

Both callbacks run on the library's thread, which has a small stack. Keep them short, and pass longer work to your own thread.
The error callback is new: it reports library errors. Values below `HYPERPULSE_LIB_ERROR_FATAL` are non-fatal; check the severity before deciding how to respond.
See `samples/demo/src/lib_error.c` for one way to handle them.


### Changed responses

- **`AT#MSWVERSION`** now returns one line, and no longer reports the network information:

  ```
  v1.1.2:  HyperPulse library: v1.0.0-g4b11e08
           Network Info: 118f3083, config-clean, 2025-12-03T10:21:55Z, 1.0.2
           OK
  v1.3.0:  #MSWVERSION: "<version>","<build>"
           OK
  ```

  Use the new `AT#MNETINFO` for the network information status.
- **`AT#MTIME?`** now prefixes the time with `#MTIME:`, as in `#MTIME: 1740000000000`, and returns `ERROR` while the device has no valid time.
  The `#MTIME` notification is no longer followed by `OK`.
- **`AT#MSEND=<length>,<data>`** now returns `#MSEND: <msg_id>` before `OK`. Use the id to match the message's `#MSENT` result.

### Additions

- **`AT#MSEND=<length>,<data>,<priority>`** sets a message priority from 0 (highest) to 9 (lowest). Without it, the priority is 5.
- **`AT#MMODE`** adds mode `3`, hybrid satellite and terrestrial operation.
- **New commands:** `AT#MSENT` for send results, `AT#MMSGQ` for queue management, `AT#MNETINFO` for the network information status, `AT#MLOCSRC` with the `#MREQUESTLOC` notification for an external location source, and `AT#MSETTIME` / `AT#MUPDATETIME` for time.

See the [AT Command Reference Manual](https://docs.myriota.com/hyperpulse-lib/md_docs_2AT__commands.html) for the full syntax.

## Modem antenna settings

In v1.1.2 the sample applications sent `AT%XANTCFG=1` themselves, and set `CONFIG_MODEM_ANTENNA` and `CONFIG_MODEM_ANTENNA_AT_COEX0` in their board configuration files.
The HyperPulse DK board files now apply both settings.

If your application was based on a v1.1.2 sample, remove:
- the code that sends `AT%XANTCFG=1`
- `CONFIG_MODEM_ANTENNA` and `CONFIG_MODEM_ANTENNA_AT_COEX0` from `boards/myriota_hyperpulse_dk_nrf9151_circuitdojo_ns.conf`

On custom hardware, see [GNSS LNA Control](./integration_notes.md#gnss-lna-control).

## Board revisions

The HyperPulse DK target now builds for board revision 5 by default. Revisions 1 and 2 are no longer supported.
To build for revision 3 or 4, add it to the board name, for example `myriota_hyperpulse_dk@3/nrf9151/circuitdojo_ns`.

## Applications outside the module

The v1.1.2 samples found `lib/config/nrf91_soc.conf` at a fixed path under `$ZEPHYR_BASE`.
The v1.3.0 samples use `HYPERPULSE_MODULE_PATH`, which defaults to the module the sample is in.
If you copied a sample out of the module, set it when you build:

```
west build ... -- -DHYPERPULSE_MODULE_PATH=<path to myriota-hyperpulse>
```

## Modem firmware

v1.3.0 supports modem firmware mfw_nrf9151-ntn_1.0.1. v1.1.2 used mfw_nrf9151-ntn_1.0.0-1.alpha.
Program the new application first, then update the modem firmware: the v1.3.0 application also runs with the earlier firmware, but the v1.1.2 application may not run with the new one.
See [Modem Firmware](../README.md#9-modem-firmware) in the README.
