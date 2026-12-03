# SPDX-License-Identifier: MIT
# Copyright (c) 2026 The RadioFoundry Authors
# Copyright (c) 2026 johnmeissner (radiofoundry-repeater)
## title: Repeater
## summary: Comes up as a DMR single frequency repeater at every boot.
##
## A release variant (make VARIANT=repeater): the full build plus the boot repeater (docs/spec/sfr.md 7). At every
## start the radio enters its VFO as a standalone SFR repeater: one frequency, DMR, every talk group on its color code,
## each call taken on the slot it comes in on and repeated on the other. The frequency, color code, slot, framing and
## hang come from CONFIG_BOOT_REPEATER_* (config/features.mk); the command line sets them.

CONFIG_BOOT_REPEATER ?= y
