/*
	This file is part of TWRP/TeamWin Recovery Project.

	TWRP is free software: you can redistribute it and/or modify
	it under the terms of the GNU General Public License as published by
	the Free Software Foundation, either version 3 of the License, or
	(at your option) any later version.

	TWRP is distributed in the hope that it will be useful,
	but WITHOUT ANY WARRANTY; without even the implied warranty of
	MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
	GNU General Public License for more details.

	You should have received a copy of the GNU General Public License
	along with TWRP.  If not, see <http://www.gnu.org/licenses/>.
*/

// allow for GUI interaction from a D-pad on devices without a touchscreen
//
// One focusable area of the current page or overlay has the focus.
// The arrow keys move it to the nearest area in that direction.
// OK sends the touch events of a tap on its
// A slider follows OK or RIGHT for however long the key is held and acts upon release at its end.

#include <linux/input.h>
#include <stdlib.h>
#include <time.h>
#include <map>
#include <vector>

#include "../twcommon.h"
#if __has_include("minuitwrp/minui.h")
#include "minuitwrp/minui.h"
#else
#include "../minuitwrp/minui.h" // TWRP 9 and 10
#endif
#include "rapidxml.hpp"
#include "objects.hpp"
#include "blanktimer.hpp"
#include "keypadnav.hpp"

// "from:to,from:to,..." in Linux key codes
#ifndef TW_KEYPAD_NAV_KEYMAP
#define TW_KEYPAD_NAV_KEYMAP ""
#endif

namespace
{

const int HOLD_MS = 500;
const int REPEAT_MS = 100;
const int SLIDER_STEPS = 10;
const COLOR RING_COLOR(255, 193, 7);

struct Focus
{
	ActionObject* object;
	FocusRect rect;
	bool used; // a key has acted on this focus
};

enum HeldAction { HELD_NONE, HELD_MOVE, HELD_TAP, HELD_SLIDE, HELD_ERASE, HELD_FORWARD };

std::map<Page*, Focus> pageFocus;
FocusRect lastUsed;

HeldAction heldAction = HELD_NONE;
int heldKey = 0;
int forwardedKey = 0;
bool repeating = false;
timespec heldSince;

bool touchActive = false;
int touchX, touchY;
FocusRect slideRect;
int slideSteps;

int MapKey(int code)
{
	static std::map<int, int> keymap;
	static bool loaded = false;

	if (!loaded) {
		loaded = true;
		const char* p = TW_KEYPAD_NAV_KEYMAP;
		while (*p) {
			char* end;
			int from = strtol(p, &end, 10);
			if (end == p || *end != ':') {
				LOGERR("Invalid TW_KEYPAD_NAV_KEYMAP at '%s'\n", p);
				break;
			}
			keymap[from] = strtol(end + 1, &end, 10);
			p = (*end == ',') ? end + 1 : end;
		}
	}
	std::map<int, int>::iterator it = keymap.find(code);
	return it == keymap.end() ? code : it->second;
}

std::vector<FocusCandidate> Candidates(const std::vector<FocusTarget>& targets)
{
	std::vector<FocusCandidate> candidates;
	for (size_t i = 0; i < targets.size(); i++) {
		FocusCandidate candidate = {targets[i].rect, targets[i].object->IsFocusPreferred()};
		candidates.push_back(candidate);
	}
	return candidates;
}

void SetFocus(Page* page, const FocusTarget& target, int direction)
{
	Focus& focus = pageFocus[page];
	bool entered = focus.object != target.object;
	focus.object = target.object;
	focus.rect = target.rect;
	if (entered)
		target.object->FocusEnter(direction);
}

// finds the page's focus among its current targets
Focus* ResolveFocus(Page* page, const std::vector<FocusTarget>& targets)
{
	if (targets.empty())
		return NULL;

	std::map<Page*, Focus>::iterator it = pageFocus.find(page);
	if (it != pageFocus.end() && it->second.used) {
		const FocusTarget* nearest = NULL;
		for (size_t i = 0; i < targets.size(); i++) {
			if (targets[i].object == it->second.object &&
					(!nearest ||
							KeypadNavGeometry::Distance(targets[i].rect, it->second.rect) <
									KeypadNavGeometry::Distance(nearest->rect, it->second.rect)))
				nearest = &targets[i];
		}
		if (nearest) {
			it->second.rect = nearest->rect;
			return &it->second;
		}
	}
	SetFocus(page, targets[KeypadNavGeometry::Start(Candidates(targets), lastUsed, gr_fb_height())],
			0);
	Focus& focus = pageFocus[page];
	focus.used = false;
	return &focus;
}

void Move(int key)
{
	Page* page = PageManager::GetFocusPage();
	std::vector<FocusTarget> targets;
	if (page)
		page->GetFocusTargets(targets);
	Focus* focus = ResolveFocus(page, targets);
	if (!focus)
		return;

	focus->used = true;
	if (!focus->object->FocusKey(key)) {
		FocusDirection direction = key == KEY_UP   ? FOCUS_UP :
								   key == KEY_DOWN ? FOCUS_DOWN :
								   key == KEY_LEFT ? FOCUS_LEFT :
													 FOCUS_RIGHT;
		int next = KeypadNavGeometry::Next(
				Candidates(targets), focus->rect, direction, gr_fb_height());
		if (next == KeypadNavGeometry::NONE)
			return;
		SetFocus(page, targets[next], key == KEY_UP ? -1 : key == KEY_DOWN ? 1 : 0);
	}
	gui_forceRender();
}

void Touch(TOUCH_STATE state)
{
	if (touchActive && PageManager::NotifyTouch(state, touchX, touchY) > 0)
		touchActive = false;
}

bool Press(int key)
{
	Page* page = PageManager::GetFocusPage();
	std::vector<FocusTarget> targets;
	if (page)
		page->GetFocusTargets(targets);
	Focus* focus = ResolveFocus(page, targets);
	if (!focus)
		return false;

	bool slider = focus->object->IsFocusSlider();
	if (key != KEY_ENTER && !slider)
		return false;

	focus->used = true;
	lastUsed = focus->rect;
	slideRect = slider ? focus->rect : focus->object->GetFocusHighlight(focus->rect);
	slideSteps = 0;
	touchX = slider ? slideRect.x + 1 : KeypadNavGeometry::CenterX(slideRect);
	touchY = KeypadNavGeometry::CenterY(slideRect);
	touchActive = true;
	heldAction = slider ? HELD_SLIDE : HELD_TAP;
	Touch(TOUCH_START);
	gui_forceRender();
	return true;
}

void Forward(int key)
{
	forwardedKey = key;
	heldAction = HELD_FORWARD;
	PageManager::GetHardwareKeyboard()->KeyDown(key);
}

void KeyPress(int key)
{
	switch (key) {
	case KEY_ENTER:
		Press(key);
		break;
	case KEY_RIGHT:
		if (Press(key))
			break;
		// fall through
	case KEY_LEFT:
	case KEY_UP:
	case KEY_DOWN:
		heldAction = HELD_MOVE;
		Move(key);
		break;
	case KEY_BACKSPACE:
		if (PageManager::NotifyCharInput(KEYBOARD_BACKSPACE) == 0)
			heldAction = HELD_ERASE;
		else
			Forward(KEY_BACK);
		break;
	default:
		// TWRP knows these keys, reached through the key map
		Forward(key);
		break;
	}
}

void KeyRelease()
{
	HeldAction action = heldAction;
	heldAction = HELD_NONE;
	heldKey = 0;

	if (action == HELD_TAP || action == HELD_SLIDE) {
		Touch(TOUCH_RELEASE);
		touchActive = false;
		gui_forceRender();
	} else if (action == HELD_FORWARD) {
		PageManager::GetHardwareKeyboard()->KeyUp(forwardedKey);
	}
}

void KeyRepeat()
{
	switch (heldAction) {
	case HELD_MOVE:
		Move(heldKey);
		break;
	case HELD_TAP:
		Touch(repeating ? TOUCH_REPEAT : TOUCH_HOLD);
		break;
	case HELD_SLIDE:
		if (slideSteps < SLIDER_STEPS)
			slideSteps++;
		touchX = slideRect.x + slideRect.w * slideSteps / SLIDER_STEPS;
		Touch(TOUCH_DRAG);
		break;
	case HELD_ERASE:
		PageManager::NotifyCharInput(KEYBOARD_BACKSPACE);
		break;
	default:
		break;
	}
}

} // namespace

bool KeypadNav::HandleKey(int code, int value)
{
	if (value == 2)
		return true; // poll times the repeats

	int key = MapKey(code);
	switch (key) {
	case KEY_UP:
	case KEY_DOWN:
	case KEY_LEFT:
	case KEY_RIGHT:
	case KEY_ENTER:
	case KEY_BACKSPACE:
	case KEY_BACK:
	case KEY_HOMEPAGE:
		break;
	default:
		if (key == code)
			return false;
	}

	if (value == 0) {
		if (key == heldKey)
			KeyRelease();
		return true;
	}

	// the key that wakes the screen does nothing else
	if (blankTimer.isScreenOff())
		return true;

	if (heldKey)
		KeyRelease();
	heldKey = key;
	repeating = false;
	clock_gettime(CLOCK_MONOTONIC, &heldSince);
	KeyPress(key);
	return true;
}

bool KeypadNav::IsKeyHeld()
{
	return heldAction != HELD_NONE && heldAction != HELD_FORWARD;
}

void KeypadNav::Poll()
{
	if (!IsKeyHeld())
		return;

	timespec now;
	clock_gettime(CLOCK_MONOTONIC, &now);
	long elapsed =
			(now.tv_sec - heldSince.tv_sec) * 1000 + (now.tv_nsec - heldSince.tv_nsec) / 1000000;
	if (elapsed < (repeating ? REPEAT_MS : HOLD_MS))
		return;
	heldSince = now;
	KeyRepeat();
	repeating = true;
}

void KeypadNav::Render()
{
	Page* page = PageManager::GetFocusPage();
	std::vector<FocusTarget> targets;
	if (page)
		page->GetFocusTargets(targets);
	Focus* focus = ResolveFocus(page, targets);
	if (!focus)
		return;

	FocusRect r = focus->object->GetFocusHighlight(focus->rect);
	int line = std::max(2, std::min(gr_fb_width(), gr_fb_height()) / 135);
	gr_color(RING_COLOR.red, RING_COLOR.green, RING_COLOR.blue, RING_COLOR.alpha);
	gr_fill(r.x, r.y, r.w, line);
	gr_fill(r.x, r.y + r.h - line, r.w, line);
	gr_fill(r.x, r.y + line, line, r.h - 2 * line);
	gr_fill(r.x + r.w - line, r.y + line, line, r.h - 2 * line);
}
