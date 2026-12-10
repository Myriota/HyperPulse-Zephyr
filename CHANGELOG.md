# Changelog

## Unreleased

### Breaking changes

* nRF Connect SDK v3.2.0 is required
* Updated the library API and the AT command interface, see [Migrating from v1.1.2 to v1.3.0](./docs/migrating_to_v1.3.md) and the [HyperPulse library documentation](https://docs.myriota.com/hyperpulse-lib/)
* Removed `hyperpulse_lib_unsolicited_at_response_app_handler()`. Register a notification callback with `hyperpulse_lib_register_callbacks()` instead; an application that still defines the old function builds without error but receives no notifications
* `hyperpulse_lib_init()` now takes a `hyperpulse_lib_config_t` with the network mode and the antenna switch configuration
* `AT#MSWVERSION` returns a single `#MSWVERSION:` line, and the network information moved to the new `AT#MNETINFO`
* `AT#MTIME?` responses start with `#MTIME:`
* HyperPulse Developer Board revisions 1 and 2 are no longer supported. Revision 5 is now the default; to build for revision 3 or 4, add it to the board name, e.g. `myriota_hyperpulse_dk@3/nrf9151/circuitdojo_ns`

### New

* Updated the HyperPulse library to v1.3.0
* Added hybrid satellite and terrestrial network operation
* Added uplink message priorities, send results and queue management
* Added HyperPulse Developer Board revisions 4 and 5 and antenna switch support
* Updated the supported modem firmware to mfw_nrf9151-ntn_1.0.1
* Queued uplink messages are kept across a warm reset
* Added integration notes for custom hardware: antenna switch and GNSS LNA control
* The HyperPulse Developer Board now configures the modem antenna itself (`AT%XANTCFG=1`, and `AT%XCOEX0=1,1,1565,1586` for the onboard GNSS antenna), so the sample applications no longer need to set them

## v1.1.2

* Fixed floating input shoot-through during sleep modes on the HyperPulse Developer Board
* Added list of supported modem firmware and download links
* Updated documentation to explicitly specify the supported version of `pyocd`

## v1.1.1

* Sample applications will print the ICCID from the USIM card (if present) on startup.

## v1.1.0

* Updated the HyperPulse library to v1.1.0
* Improved demo application LED blinking behavior while waiting for the initial GNSS fix
* Enhanced README.md with clearer documentation

## v1.0.0

* Initial Release
