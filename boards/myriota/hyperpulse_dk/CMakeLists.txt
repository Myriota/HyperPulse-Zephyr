# Copyright (c) 2024 Circuit Dojo
#
# Copyright (c) Myriota Pty Ltd
#
# Modified by Myriota for the HyperPulse DK.
#
# SPDX-License-Identifier: Apache-2.0

zephyr_library()
zephyr_library_sources_ifdef(CONFIG_MYRIOTA_HYPERPULSE_DK_PMIC_STARTUP startup.c)
zephyr_library_sources_ifdef(CONFIG_NRF_MODEM_LIB antenna.c)
