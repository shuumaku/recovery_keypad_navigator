#!/usr/bin/env python3
"""Install the keypad navigator into a TWRP or OrangeFox recovery source tree.

usage: install.py [--check | --remove] RECOVERY_DIR

  RECOVERY_DIR   bootable/recovery of the build tree
  --check        Check state (whether or not if is installed, or can be installed)
  --remove       Remove keypad navigator

"""

import argparse
import re
import sys
from pathlib import Path
from typing import Literal

# (file, anchor, relative position to anchor, text)
Hook = tuple[str, str, Literal["before", "after"], str]

SOURCES = Path(__file__).resolve().parent / "src"
FILES = [
    "keypadnav.cpp",
    "keypadnav.hpp",
    "keypadnav.mk",
    "keypadnav_geometry.hpp",
    "keypadnav_widgets.cpp",
]

VISIBLE = (
    "\tvirtual void GetFocusAreas(std::vector<FocusRect>& areas) "
    "{ if (isConditionTrue()) AddActionFocusArea(areas); }\n"
)
AREAS = "\tvirtual void GetFocusAreas(std::vector<FocusRect>& areas);\n"
KEY = "\tvirtual bool FocusKey(int key);\n"

ACTION_OBJECT = """\
public:
	// if none, the object is hidden
	virtual void GetFocusAreas(std::vector<FocusRect>& areas __unused) {}

	virtual FocusRect GetFocusHighlight(const FocusRect& area) { return area; }

	// moving up (-1), down (1) or otherwise (0)
	virtual void FocusEnter(int direction __unused) {}

	// offer an arrow key to the focused object
	virtual bool FocusKey(int key __unused) { return false; }

	virtual bool IsFocusPreferred() { return false; }

	virtual bool IsFocusSlider() { return false; }

protected:
	void AddActionFocusArea(std::vector<FocusRect>& areas) {
		if (mActionW > 0 && mActionH > 0) {
			FocusRect area = { mActionX, mActionY, mActionW, mActionH };
			areas.push_back(area);
		}
	}

"""


def class_start(name: str) -> str:
    return rf"class {name}\s*:[^{{;]*\{{\s*\npublic:\n"


HOOKS: list[Hook] = [
    ("pages.hpp", r'#include "gui\.hpp"\n', "after", '#include "keypadnav.hpp"\n'),
    (
        "pages.hpp",
        r"\tvirtual void SetPageFocus\(int inFocus\);\n",
        "after",
        "\tvoid GetFocusTargets(std::vector<FocusTarget>& targets);\n",
    ),
    (
        "pages.hpp",
        r"\tstd::string GetCurrentPage\(\) const;\n",
        "after",
        "\t// The page that receives input: the topmost overlay or the current page\n"
        "\tPage* GetFocusPage() const;\n",
    ),
    (
        "pages.hpp",
        r"\tstatic std::string GetCurrentPage\(\);\n",
        "after",
        "\tstatic Page* GetFocusPage();\n",
    ),
    (
        "pages.cpp",
        r"\tint res = \(mCurrentSet \? mCurrentSet->Render\(\) : -1\);\n",
        "after",
        "#ifdef TW_KEYPAD_NAV\n\tKeypadNav::Render();\n#endif\n",
    ),
    (
        "objects.hpp",
        r"\tint mActionX, mActionY, mActionW, mActionH;\n",
        "before",
        ACTION_OBJECT,
    ),
    ("objects.hpp", class_start("GUIButton"), "after", VISIBLE),
    ("objects.hpp", class_start("GUICheckbox"), "after", VISIBLE),
    (
        "objects.hpp",
        class_start("GUISlider"),
        "after",
        VISIBLE + "\tvirtual bool IsFocusSlider() { return true; }\n",
    ),
    ("objects.hpp", class_start("GUISliderValue"), "after", VISIBLE + KEY),
    ("objects.hpp", class_start("GUIInput"), "after", VISIBLE + KEY),
    ("objects.hpp", class_start("GUIKeyboard"), "after", AREAS),
    ("objects.hpp", class_start("GUIConsole"), "after", AREAS + KEY),
    (
        "objects.hpp",
        class_start("GUIScrollList"),
        "after",
        AREAS + KEY + "\tvirtual FocusRect GetFocusHighlight(const FocusRect& area);\n"
        "\tvirtual void FocusEnter(int direction);\n"
        "\tvirtual bool IsFocusPreferred() { return allowSelection; }\n"
        "protected:\n"
        "\tsize_t focusedItem = 0; // item with the focus while the list has it\n"
        "public:\n",
    ),
    (
        "gui.cpp",
        r"\nbool InputHandler::processInput\(int timeout_ms\)\n\{\n",
        "after",
        "#ifdef TW_KEYPAD_NAV\n\tKeypadNav::Poll();\n#endif\n",
    ),
    (
        "gui.cpp",
        r"\nvoid InputHandler::process_EV_KEY\(input_event& ev\)\n\{\n",
        "after",
        "#ifdef TW_KEYPAD_NAV\n\tif (KeypadNav::HandleKey(ev.code, ev.value))\n\t\treturn;\n#endif\n",
    ),
    (
        "gui.cpp",
        r"\n\t+input_timeout_ms = idle_frames > 15 \? 1000 : 0;\n",
        "after",
        "#ifdef TW_KEYPAD_NAV\n\t\t\tif (KeypadNav::IsKeyHeld())\n\t\t\t\tinput_timeout_ms = 0;\n#endif\n",
    ),
    (
        "input.cpp",
        r"\nint GUIInput::NotifyCharInput\(int key\)\n\{\n",
        "after",
        "#ifdef TW_KEYPAD_NAV\n"
        "\t// Clear erases, and goes back once there is nothing to erase\n"
        "\tif (HasInputFocus && key == KEYBOARD_BACKSPACE && mValue.empty())\n\t\treturn 1;\n#endif\n",
    ),
    (
        "fileselector.cpp",
        r"\n\t+if \(item_selected < folderSize\) \{\n",
        "after",
        "\t\t\tfocusedItem = 0; // the list will show another folder\n",
    ),
]
SOONG_HOOKS: list[Hook] = [
    (
        "Android.bp",
        r'        "keyboard\.cpp",\n',
        "after",
        '        "keypadnav.cpp",\n        "keypadnav_widgets.cpp",\n',
    ),
    (
        "libguitwrp_defaults.go",
        r"\n\treturn cflags\n",
        "before",
        '\tif keypadNav := ctx.Config().VendorConfig("keypadNav"); keypadNav.IsSet("keymap") {\n'
        '\t\tcflags = append(cflags, "-DTW_KEYPAD_NAV",\n'
        '\t\t\t"-DTW_KEYPAD_NAV_KEYMAP=\\""+keypadNav.String("keymap")+"\\"")\n\t}\n',
    ),
]
MAKE_HOOKS: list[Hook] = [
    (
        "Android.mk",
        r"\ninclude \$\(BUILD_STATIC_LIBRARY\)\n",
        "before",
        "LOCAL_SRC_FILES += keypadnav.cpp keypadnav_widgets.cpp\n"
        "ifeq ($(TW_KEYPAD_NAV), true)\n"
        "    LOCAL_CFLAGS += -DTW_KEYPAD_NAV -DTW_KEYPAD_NAV_KEYMAP='\"$(strip $(TW_KEYPAD_NAV_KEYMAP))\"'\n"
        "endif\n",
    ),
]


class InstallError(Exception):
    pass


def marker(name: str, word: str) -> str:
    return f"{'#' if name.endswith('.mk') else '//'} keypadnav {word}\n"


def without_hooks(name: str, text: str) -> str:
    begin, end = re.escape(marker(name, "begin")), re.escape(marker(name, "end"))
    text = re.sub(rf"{begin}.*?{end}", "", text, flags=re.S)
    if "keypadnav" in text.lower():
        raise InstallError(
            f"gui/{name}: holds a keypad navigator that this script did not install "
            "(the patch in orangefox_keypad_nav?)"
        )
    return text


def hooked(gui: Path) -> dict[str, str]:
    build_hooks = (
        SOONG_HOOKS if (gui / "libguitwrp_defaults.go").exists() else MAKE_HOOKS
    )
    texts: dict[str, str] = {}
    problems: list[str] = []
    for name, anchor, position, addition in HOOKS + build_hooks:
        if name not in texts:
            texts[name] = without_hooks(name, (gui / name).read_text())
        matches = list(re.finditer(anchor, texts[name]))
        if len(matches) != 1:
            problems.append(f"gui/{name}: {len(matches)} matches for {anchor!r}")
            continue
        match = matches[0]
        # An anchor's leading newline ties it to the start of a line
        at = (
            match.end()
            if position == "after"
            else match.start() + match.group().startswith("\n")
        )
        block = marker(name, "begin") + addition + marker(name, "end")
        texts[name] = texts[name][:at] + block + texts[name][at:]
    if problems:
        raise InstallError(
            "this source tree does not match the hooks:\n  " + "\n  ".join(problems)
        )
    return texts


def hooked_names(gui: Path) -> list[str]:
    names = {hook[0] for hook in HOOKS + SOONG_HOOKS + MAKE_HOOKS}
    return sorted(name for name in names if (gui / name).exists())


def main() -> None:
    parser = argparse.ArgumentParser(
        description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter
    )
    parser.add_argument("recovery", type=Path)
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument("--check", action="store_true")
    mode.add_argument("--remove", action="store_true")
    options = parser.parse_args()
    gui = options.recovery / "gui"
    if not (gui / "objects.hpp").exists():
        sys.exit(f"{options.recovery}: not a TWRP recovery source tree")

    try:
        if options.remove:
            texts = {
                name: without_hooks(name, (gui / name).read_text())
                for name in hooked_names(gui)
            }
        else:
            texts = hooked(gui)
    except InstallError as error:
        sys.exit(str(error))

    if options.check:
        current = all(
            (gui / name).read_text() == text for name, text in texts.items()
        ) and all(
            (gui / name).exists()
            and (gui / name).read_text() == (SOURCES / name).read_text()
            for name in FILES
        )
        print("installed and up to date" if current else "can be installed")
        return
    for name, text in texts.items():
        if (gui / name).read_text() != text:
            (gui / name).write_text(text)
    for name in FILES:
        if options.remove:
            (gui / name).unlink(missing_ok=True)
        elif (
            not (gui / name).exists()
            or (gui / name).read_text() != (SOURCES / name).read_text()
        ):
            (gui / name).write_text((SOURCES / name).read_text())
    print("removed" if options.remove else "installed")


main()
