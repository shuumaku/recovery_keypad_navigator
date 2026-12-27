# Include from BoardConfig.mk, after TW_KEYPAD_NAV_KEYMAP:
#
#   TW_KEYPAD_NAV_KEYMAP := 756:172,764:114
#   include bootable/recovery/gui/keypadnav.mk
#
# TWRP 9 and 10 read TW_KEYPAD_NAV in gui/Android.mk. From TWRP 11 on, the GUI
# is built by Soong, which sees only the variables of a config namespace.
TW_KEYPAD_NAV := true

SOONG_CONFIG_NAMESPACES += keypadNav
SOONG_CONFIG_keypadNav := keymap
SOONG_CONFIG_keypadNav_keymap := $(strip $(TW_KEYPAD_NAV_KEYMAP))
