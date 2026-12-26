// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#define SMEXT_CONF_NAME "TR263 F12 capacity observer"
#define SMEXT_CONF_DESCRIPTION "One-map, read-only SM22 observation"
#define SMEXT_CONF_VERSION "0.12.0"
#define SMEXT_CONF_AUTHOR "TankRun"
#define SMEXT_CONF_URL ""
#define SMEXT_CONF_LOGTAG "TR263F12"
#define SMEXT_CONF_LICENSE "GPL"
#define SMEXT_CONF_DATESTRING "2026-12-25"
#define SMEXT_LINK(name) SDKExtension *g_pExtensionIface = name;
#define SMEXT_CONF_METAMOD
#define META_NO_HL2SDK
#define SMEXT_ENABLE_PLAYERHELPERS
#define SMEXT_ENABLE_GAMEHELPERS