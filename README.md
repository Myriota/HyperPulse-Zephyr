# Myriota HyperPulse™ Zephyr Library
[![Docs](https://img.shields.io/badge/Docs-Online-blue)](https://docs.myriota.com/hyperpulse-lib/)

The Myriota HyperPulse™ Library provides the software solution for enabling IoT connectivity over Myriota's Non-Terrestrial Network (NTN), on its own or in hybrid operation with terrestrial cellular networks.
It provides users with necessary source files and artifacts to integrate into their applications. The library comes
bundled with sample applications and reference documentation for accelerated product development.

> [!TIP]
> 📚 **Documentation Site**\
> Myriota HyperPulse™ API reference and AT command manual:\
> https://docs.myriota.com/hyperpulse-lib/

> [!NOTE]
> Upgrading from v1.1.2? See [Migrating from v1.1.2 to v1.3.0](./docs/migrating_to_v1.3.md).

> [!NOTE]
> Currently, this library supports Nordic Semiconductor nRF9151 SoC only.

> [!NOTE]
> Uplink and downlink message payloads are limited to 250 bytes.
> `AT#MSEND` returns `ERROR` for a larger payload, and a larger downlink payload is discarded without a `#MRECV` notification.


### Setup For Local Installation

There are different ways to setup the HyperPulse Zephyr library, depending on your preferred development environment.
1. [Using Visual Studio Code and the nRF Connect for VS Code extension](#nrf-connect-for-visual-studio-code)
2. [Using command line and nRF Util](#command-line-and-nrf-util)

---

## nRF Connect for Visual Studio Code

### 1. Setup

1.1. Install [nRF Connect for VS Code](https://www.nordicsemi.com/Products/Development-tools/nRF-Connect-for-VS-Code) extension.

1.2. Click on the extension. Under "Manage SDKs" select "Install SDK" action.

![Install SDK](docs/assets/install_sdk.png)

1.3. Select the Third-party Git Repository url option.

![Select 3rd Party URL](docs/assets/third_party_url.png)

1.4. When prompted for the URL, enter `https://github.com/Myriota/HyperPulse-Zephyr`.

![Enter HyperPulse Repository URL](docs/assets/hyperpulse_url.png)

1.5 Select the latest version available.

![Select Version](docs/assets/version-select.png)

1.6. Select the SDK installation Location.

![Select Install Path](docs/assets/install_location.png)

> [!IMPORTANT]
> For Windows Users: As the operating system doesn’t handle long file paths well,
> ensure the installation path is short and close to the root `C:\` dir.
> For example `C:\hyperpulse` is used in this guide.

> [!NOTE]
> This process will download a full copy of Zephyr and NCS, which is required for any project
> that uses a west manifest file. It will take some time to download all the dependencies.

1.7. Wait for the "Successfully installed" notification in bottom right corner.

![Install Success](docs/assets/install-success.png)

### 2. Building Applications

2.1. Click the `Open Existing Application` button from the Applications tab and choose,
for example, the  `modules/lib/myriota-hyperpulse/samples/demo` folder.

![Open Application](docs/assets/build_open_app.png)

2.2. Then click the `Add Build Configuration` button.

![Build Configuration](docs/assets/build_add_config.png)

2.3. Select the target board

  The following board targets are tested and supported by the HyperPulse-Zephyr sample applications:
  1. nRF9151 DK (target name: `nrf9151dk/nrf9151/ns`)
  2. Myriota HyperPulse DK (target name: `myriota_hyperpulse_dk/nrf9151/circuitdojo_ns`)

> [!IMPORTANT]
> The HyperPulse DK target builds for board revision 5 by default.
> For revision 3 or 4, add the revision to the target name, e.g. `myriota_hyperpulse_dk@3/nrf9151/circuitdojo_ns`.

> [!TIP]
> It is recommended to set the build directory as `build/<board>`.

> [!TIP]
> If you have custom hardware, you can build the sample applications by migrating the board configuration accordingly. See [Custom Hardware](#custom-hardware) and the [Integration Notes](./docs/integration_notes.md).

2.4. Please ensure the `Use sysbuild` checkbox is checked.

![Use Sysbuild](docs/assets/build_select_sysbuild.png)

2.5. Click `Generate and Build` to initiate the build process.

![Build Complete](docs/assets/build_complete.png)

Once you get the above output, you're good to go!

### 3. Programming Devices

Programming from the VS Code UI has not been tested with these sample applications.
Use the [command line instructions](#7-programming-devices) from a terminal.

### 4. Network Information

Generating and programming Network Information from the VS Code UI is not supported yet.
Use the [command line instructions](#8-network-information) from a terminal.

### 5. Modem Firmware

Please follow the [command line instructions](#9-modem-firmware)

---

## Command Line and nRF Util

### 1. Install nrfutil

  Download the nRF Util tool from [Nordic Semiconductor](https://www.nordicsemi.com/Products/Development-tools/nRF-Util/Download#infotabs)

> [!TIP]
> For Linux: issue the command `sudo mv nrfutil /usr/local/bin; chmod +x /usr/local/bin/nrfutil` to install nRF Util.

### 2. Install nRF Connect SDK and Toolchain

  Supported NCS version(s):
  - v3.2.0

  Follow the version-specific installation instructions here: [Install NCS v3.2.0](https://docs.nordicsemi.com/bundle/ncs-3.2.0/page/nrf/installation/install_ncs.html)

  The build prints a warning if your Zephyr or nRF Connect SDK version or commit differs from the one the HyperPulse library was built with.

### 3. Generate Environment Variables:

  Linux/macOS:
  ```
  mkdir <ncs_base_dir>/env
  nrfutil toolchain-manager install --ncs-version v3.2.0
  nrfutil toolchain-manager env --as-script sh > <ncs_base_dir>/env/ncs_3.2.0.sh
  ```

  Windows:
  ```
  mkdir <ncs_base_dir>\env
  nrfutil toolchain-manager install --ncs-version v3.2.0
  nrfutil toolchain-manager env --as-script cmd > <ncs_base_dir>\env\ncs_3.2.0.cmd
  ```

### 4. Adding the HyperPulse Library:

  ```
  cd <ncs_base_dir>/v3.2.0
  git clone git@github.com:Myriota/HyperPulse-Zephyr.git modules/lib/myriota-hyperpulse
  source ~/<ncs_base_dir>/env/ncs_3.2.0.sh
  west config manifest.path modules/lib/myriota-hyperpulse
  west update
  ```

### 5. Using the HyperPulse Library:

Refer to sample applications provided with this library to speed up your app development.
1. [Demo Application](./samples/demo/README.md): starts in satellite-only (`ntn`) mode. Switch to hybrid mode with the `cfg mode` shell command, see [Network Mode](./samples/demo/README.md#network-mode).
2. [AT Modem Application](./samples/at_modem/README.md): starts in satellite-only (`ntn`) mode. Change the mode with the `AT#MMODE` command.

Both applications start in hybrid mode instead when `CONFIG_HYPERPULSE_SAMPLE_DEFAULT_MODE_HYBRID=y` is set in the application's `prj.conf` or passed to the build, see [Build command](#build-command). In the demo application, a mode saved with `cfg mode` takes precedence over this build option. Programming with `--recover`, or a chip erase, deletes the saved mode.

#### Testing the terrestrial network (TN)

To try the terrestrial network (TN) with a sample application:

1. Enable merging of the application and network information in the application's `sysbuild.conf`, see [Merge Application and Network Information](#merge-application-and-network-information).
2. Build the application with `-DCONFIG_HYPERPULSE_SAMPLE_DEFAULT_MODE_HYBRID=y`, see [Build command](#build-command).
3. Program the merged file. This chip-erases the device, so that no previously saved configuration is retained, see [Programming Merged Application and Network Information](#programming-merged-application-and-network-information).
4. Place the device indoors where TN coverage is available.

To work on the TN, the device does not need a GNSS fix or a host-supplied time and location.

### 6. Building Applications

#### Setup Environment
Either run the build inside the virtual environment from `nrfutil toolchain-manager`, or source the two env scripts

Linux/macOS:
```
source <ncs_base_dir>/env/ncs_3.2.0.sh
source <ncs_base_dir>/v3.2.0/zephyr/zephyr-env.sh
```

Windows:
```
<ncs_base_dir>\env\ncs_3.2.0.cmd
<ncs_base_dir>\v3.2.0\zephyr\zephyr-env.cmd
```


#### Supported Target Boards
The following board targets are tested and supported by the HyperPulse-Zephyr sample applications:
1. nRF9151 DK (target name: `nrf9151dk/nrf9151/ns`)
2. Myriota HyperPulse DK (target name: `myriota_hyperpulse_dk/nrf9151/circuitdojo_ns`)

> [!IMPORTANT]
> The HyperPulse DK target builds for board revision 5 by default.
> For revision 3 or 4, add the revision to the target name, e.g. `myriota_hyperpulse_dk@3/nrf9151/circuitdojo_ns`.

> [!TIP]
> If you have custom hardware, you can build the sample applications by migrating the board configuration accordingly. See [Custom Hardware](#custom-hardware) and the [Integration Notes](./docs/integration_notes.md).

#### Build command
```
west build --build-dir <build_dir> <application_dir> --board <board_string> --sysbuild --pristine
```

For example to build the demo application for the HyperPulse Developer Kit (Circuit Dojo):
```
cd <hyperpulse_zephyr_repo_root>
west build --build-dir samples/demo/build samples/demo --board myriota_hyperpulse_dk/nrf9151/circuitdojo_ns --sysbuild --pristine
```

To make a sample application start in hybrid mode instead of satellite-only mode, add `CONFIG_HYPERPULSE_SAMPLE_DEFAULT_MODE_HYBRID=y` to its `prj.conf`, or pass it after `--`. The demo applies it only when no mode has been saved, so on a board where a mode was set with `cfg mode`, erase the flash or run `cfg mode hybrid`:
```
west build --build-dir samples/demo/build samples/demo --board myriota_hyperpulse_dk/nrf9151/circuitdojo_ns --sysbuild --pristine -- -DCONFIG_HYPERPULSE_SAMPLE_DEFAULT_MODE_HYBRID=y
```

### 7. Programming Devices

For the nRF9151DK board, Nordic Semi's nRF Util tool is recommended.

> [!TIP]
> Run `nrfutil install device` to enable the firmware programming feature.

For the HyperPulse DK (Circuit Dojo), PyOCD tool is required. Install following dependencies for PyOCD

For Mac you'll need to install libusb using brew:

  macOS:
  ```
  brew install libusb

  ```

  Linux/macOS:
  ```
  python -m venv .venv
  source .venv/bin/activate
  python3 -m pip install -U pyocd==0.42.0
  ```

  Windows Cmd Prompt:
  ```
  python -m venv .venv
  .venv\Scripts\activate
  python -m pip install -U pyocd==0.42.0
  ```

#### Programming Commands
1. nRF9151DK Board:
```
nrfutil device program --firmware <file_to_program>
```

For example:
```
nrfutil device program --firmware build/merged.hex
```

2. HyperPulse Developer Kit (Circuit Dojo)

```
pyocd load --target nRF91 merged.hex
pyocd cmd --target nRF91 --command 'reset'
```

> [!TIP]
> If `pyocd load` stops part-way, program at a lower speed by adding `-f 1000000` (1 MHz) to the `pyocd` commands.

### 8. Network Information

Network information is required for Myriota HyperPulse™ supported devices to correctly attach to the Myriota HyperPulse™ Network.
The Network information is supplied as a `HEX` file and must be programmed onto the device.

#### Generating Network Information

Use the `network_info.pyz` tool provided in the repository to generate the network HEX file.

```
cd <hyperpulse_zephyr_repo_root>
python ./tools/network_info.pyz \
    --partitions-file <path_to_build_partitions.yml> \
    --partition-name hyperpulse_storage_network \
    -o <output_file_path>
```

- example
```
python ./tools/network_info.pyz \
    --partitions-file samples/demo/build/partitions.yml \
    --partition-name hyperpulse_storage_network \
    -o ./network_info.hex
```

* `--partitions-file`: Path to the partitions.yml file from your build.
* `--partition-name`: Name of the HyperPulse network storage partition.
* `-o`: Path where the generated network HEX file will be saved.

> [!TIP]
> Ensure the partitions file is from the same build as your application firmware to avoid mismatched memory layout.

> [!IMPORTANT]
> The network information will need to be reloaded onto the device
> if the application was programmed using `nrfutil device program --firmware <path_to_fw> --recover`,
> or the command `pyocd erase --target nRF91 --chip` was issued.

#### Programming Network Information

1. nRF9151DK Board
```
nrfutil device program --options chip_erase_mode=ERASE_RANGES_TOUCHED_BY_FIRMWARE --firmware <network_information_file>
nrfutil device reset
```

2. HyperPulse Developer Kit (Circuit Dojo)

```
pyocd load --target nRF91 <path to network_info.hex>
pyocd cmd --target nRF91 --command 'reset'
```

#### Merge Application and Network Information

The HyperPulse build system supports an optional feature that automatically merges
the built application firmware with dynamically generated network information.
This ensures that the latest HyperPulse network storage information is packaged
directly into a single merged `.hex` file for flashing.

#### Overview

When enabled, the build system will:
- Locate the `hyperpulse_storage_network` partition dynamically.
- Generate a `network_info.hex` file sized and positioned for that partition.
- Merge it with the application firmware into `app_and_network_info_merged.hex` for flashing.

#### How to Enable

Edit sysbuild.conf in the application directory

```
SB_CONFIG_HYPERPULSE_MERGE_APP_AND_NETWORK_INFO=y
```

> [!NOTE]
> The build has this feature disabled by default

> [!IMPORTANT]
> Enabling this setting is recommended for quick deployment and testing only.
> Do not enable this setting for production firmware.
> It is recommended to generate and program the latest network information.

#### Programming Merged Application and Network Information

1. nRF9151DK Board
```
nrfutil device program --firmware <path to app_and_network_info_merged.hex> --recover
nrfutil device reset
```


2. HyperPulse Developer Kit (Circuit Dojo)

```
pyocd erase --target nRF91 --chip
pyocd load --target nRF91 <path to app_and_network_info_merged.hex>
```

### 9. Modem Firmware

Supported Modem Firmware:

- [mfw_nrf9151-ntn_1.0.1](https://nsscprodmedia.blob.core.windows.net/prod/software-and-other-downloads/sip/nrf91x1-sip/nrf9151-ntn-modem-firmware/mfw_nrf9151-ntn_1.0.1.zip)

When upgrading a board from SDK v1.1.2, which used mfw_nrf9151-ntn_1.0.0-1.alpha, program the new application first, then update the modem firmware. The new application also runs with the earlier modem firmware, but the SDK v1.1.2 application may not run with the new one.
Programming the new application without erasing the chip keeps the network information and the demo application's saved settings. Uplink messages queued by an application from an earlier SDK version are not kept.


#### Programming Modem Firmware

1. nRF9151DK Board
```
nrfutil device program --firmware <modem_fw_zip_file>
```

For example:
```
nrfutil device program --firmware mfw_nrf9151-ntn_1.0.1.zip
```

2. HyperPulse Developer Kit (Circuit Dojo)

```
pyocd cmd --target nRF91 --command 'nrf91-update-modem-fw <modem_fw_zip_file>'
```


---

## Custom Hardware

The sample applications build for the boards listed under [Supported Target Boards](#supported-target-boards).
To run the library on your own nRF9151 board, start from the closest board definition and adapt it.
The HyperPulse DK definition is in [boards/myriota/hyperpulse_dk](./boards/myriota/hyperpulse_dk).

### Antenna Switch

If your board has an RF switch between the terrestrial and satellite/GNSS paths, see [Antenna Switch](./docs/integration_notes.md#antenna-switch) in the Integration Notes to describe it in the devicetree and pass its configuration to the HyperPulse library.

### GNSS LNA Control

If your board has a GNSS LNA controlled by the nRF9151's COEX0 pin, see [GNSS LNA Control](./docs/integration_notes.md#gnss-lna-control) in the Integration Notes to configure `AT%XCOEX0` so the LNA is enabled only while the modem receives GNSS.
