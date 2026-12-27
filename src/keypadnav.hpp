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

#ifndef _KEYPADNAV_HPP
#define _KEYPADNAV_HPP

#include "keypadnav_geometry.hpp"

class ActionObject;

struct FocusTarget
{
	ActionObject* object;
	FocusRect rect;
};

namespace KeypadNav
{
// Handles a key event (value: 1 press, 0 release, 2 kernel autorepeat).
// Returns true if the event is consumed.
bool HandleKey(int code, int value);

// Repeats a held key; called in every pass of the input loop
void Poll();

// True while Poll has to be called without delay
bool IsKeyHeld();

// Draws the ring around the focused area
void Render();
} // namespace KeypadNav

#endif // _KEYPADNAV_HPP
