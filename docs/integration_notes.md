# Integration Notes

Requirements to check when you integrate the HyperPulse library into your own application or board.

- [Antenna Switch](#antenna-switch): describe a TN/NTN antenna switch in the devicetree and pass its configuration to the library.
- [GNSS LNA Control](#gnss-lna-control): configure `AT%XCOEX0` so a GNSS LNA is enabled only while the modem receives GNSS.

## Antenna Switch

Some boards may use an RF switch to route the modem between the terrestrial (TN) path and the satellite (NTN) and GNSS path.
The HyperPulse library drives the switch itself. It selects the NTN/GNSS path for satellite and GNSS operation and the TN path otherwise.
Your application never toggles the switch pins.

The HyperPulse DK has an antenna switch from revision 5, described in [its board devicetree](../boards/myriota/hyperpulse_dk/myriota_hyperpulse_dk_nrf9151_circuitdojo_ns.dts). Earlier HyperPulse DK revisions and the nRF9151 DK have none; the board files for revisions 3 and 4 disable the node.

### 1. Describe the switch in the devicetree

Add a node with the `myriota,antenna_switch` compatible to your board's devicetree or to an application overlay, and point the `antswitch` alias at it.
The library finds the switch through this alias.

```dts
/ {
	ant_switch: ant_switch0 {
		compatible = "myriota,antenna_switch";
		ctl-gpios = <&gpio0 16 GPIO_ACTIVE_HIGH>;
		pwr-gpios = <&gpio0 15 GPIO_ACTIVE_HIGH>;
	};

	aliases {
		antswitch = &ant_switch;
	};
};
```

| Property    | Required | Description |
|-------------|----------|-------------|
| `ctl-gpios` | Yes      | Path control pin. Active selects the NTN/GNSS path, inactive selects the TN path. |
| `pwr-gpios` | No       | Switch power pin. Active powers the switch. Leave it out if the switch is always powered. |

The pin numbers above are the HyperPulse DK revision 5's. Replace them with your board's.
If your board selects the NTN/GNSS path or powers the switch with the pin driven low, use `GPIO_ACTIVE_LOW` for that pin instead of inverting your logic elsewhere.
The full binding is in [dts/bindings/myriota_antenna_switch.yaml](../dts/bindings/myriota_antenna_switch.yaml).

If your board has no antenna switch, leave out the node and the alias.

### 2. Pass the switch configuration to the library

The library reads the switch configuration from `hyperpulse_lib_config_t.antenna` when it initialises.
The header `hyperpulse_antenna_config.h` builds this configuration from the `antswitch` alias as the `HYPERPULSE_ANTENNA_CONFIG` macro.

- **Automatic initialisation (`CONFIG_HYPERPULSE_AUTO_LIB_INIT=y`, the default):** no action is needed. The library passes `HYPERPULSE_ANTENNA_CONFIG` for you and starts in satellite-only mode (`HYPERPULSE_LIB_MODE_NTN`).
- **Your application calls `hyperpulse_lib_init()` itself (`CONFIG_HYPERPULSE_AUTO_LIB_INIT=n`):** include the header and set the `antenna` field, as both sample applications do:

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

The library adds the header's directory to your include path, so no CMake changes are needed.

> [!WARNING]
> If you call `hyperpulse_lib_init()` yourself and leave out the `antenna` field, it defaults to `NULL` and the library does not drive the switch, even if the devicetree describes one.
> The build succeeds and no error is reported, but the radio may stay on the wrong antenna path, so the device cannot reach the satellite network or get a GNSS fix.

## GNSS LNA Control

### Requirement

On boards with a low-noise amplifier (LNA) on the GNSS antenna path, the LNA must be enabled only while the modem receives GNSS.
The nRF9151 controls this through its COEX0 pin, part of what Nordic calls its coexistence interface. The modem drives COEX0 when it is receiving in a frequency range you configure with the `AT%XCOEX0` command.

The HyperPulse DK enables its GNSS LNA from COEX0, and its board files configure it with:

```
AT%XCOEX0=1,1,1565,1586
```

| Parameter | Value  | Meaning |
|-----------|--------|---------|
| 1st       | `1`    | Number of frequency ranges that follow. |
| 2nd       | `1`    | COEX0 is active while the modem receives in the range. |
| 3rd       | `1565` | Start of the range, in MHz. |
| 4th       | `1586` | End of the range, in MHz. |

The range 1565–1586 MHz covers the GNSS L1/E1 band, centred on 1575.42 MHz.
The LNA is powered only while the modem receives in this range, and is off the rest of the time.

If COEX0 is not configured, the LNA is never enabled. GNSS then gets a weak signal or none, and the device takes much longer to get a fix or never gets one.
No error is reported.

See the `%XCOEX0` command in Nordic's nRF91x1 AT Commands Reference for the full syntax.

### How the HyperPulse DK applies it

The HyperPulse DK board files set the command, so applications built for the board do not need to.
The board's [Kconfig.defconfig](../boards/myriota/hyperpulse_dk/Kconfig.defconfig) enables the nRF Connect SDK modem antenna library and gives it the command as a default:

```kconfig
config MODEM_ANTENNA
	depends on NRF_MODEM_LIB
	default y

if MODEM_ANTENNA

config MODEM_ANTENNA_AT_COEX0
	default "AT\%XCOEX0=1,1,1565,1586" if MODEM_ANTENNA_GNSS_ONBOARD

endif # MODEM_ANTENNA
```

The modem antenna library sends the command every time the modem library initialises, before the application activates the modem.
The HyperPulse library does not send `AT%XCOEX0`, and does not change the setting.

The board value applies only while `CONFIG_MODEM_ANTENNA_GNSS_ONBOARD` is selected, which is the default.

### What to do in your application

- **HyperPulse DK:** no action is needed. Do not set `CONFIG_MODEM_ANTENNA_AT_COEX0` in your application unless you need a different value, as it overrides the board default.
- **nRF9151 DK:** no action is needed. The nRF Connect SDK enables the modem antenna library on this board and configures COEX0 for its onboard GNSS antenna by default.
- **Custom board with a COEX0-controlled GNSS LNA:** set the command in your board files, as the HyperPulse DK does, so every application built for the board gets it. Set the range to the GNSS band your LNA serves. If you cannot change the board files, set both options in your application's board configuration file instead:

  ```
  CONFIG_MODEM_ANTENNA=y
  CONFIG_MODEM_ANTENNA_AT_COEX0="AT\%XCOEX0=1,1,1565,1586"
  ```

- **Custom board without a COEX0-controlled LNA:** if `CONFIG_MODEM_ANTENNA` is enabled, for example to send other modem antenna settings, set `CONFIG_MODEM_ANTENNA_AT_COEX0=""` so the command is not sent. Leaving it unset uses the nRF Connect SDK default, which may still configure COEX0. If `CONFIG_MODEM_ANTENNA` is disabled, no action is needed.

Keep the backslash before `%`, as the nRF Connect SDK's own defaults for this option do.

> [!WARNING]
> `CONFIG_MODEM_ANTENNA` is enabled by default only on a few boards, such as the nRF91 DKs, and on the HyperPulse DK.
> On a custom board you must enable it, in the board files or in your application, or the COEX0 setting is never sent.

Do not send `AT%XCOEX0` from your application at runtime as well.
The modem antenna library already sends it on every modem initialisation, and two sources of the setting can disagree.
