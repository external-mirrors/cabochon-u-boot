# SPDX-License-Identifier: GPL-2.0+
#
# Copyright (c) 2011 The Chromium OS Authors.
#
# (C) Copyright 2008
# Graeme Russ, graeme.russ@gmail.com.
#
# (C) Copyright 2006
# Wolfgang Denk, DENX Software Engineering, wd@denx.de.
#
# (C) Copyright 2002
# Daniel Engström, Omicron Ceti AB, daniel@omicron.se.

obj-$(CONFIG_$(XPL_)COREBOOT_SYSINFO) += cb_sysinfo.o
obj-$(CONFIG_SYS_COREBOOT) += timestamp.o
ifndef CONFIG_XPL_BUILD
obj-$(CONFIG_SYS_COREBOOT) += sdram.o
endif

# x86 always looks for the tables, to find out if it was chain-loaded
ifneq ($(CONFIG_X86)$(CONFIG_SYS_COREBOOT),)
obj-y += detect.o
endif
