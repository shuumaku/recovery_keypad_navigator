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

// Plain C++ without TWRP headers; which area the focus goes to

#ifndef _KEYPADNAV_GEOMETRY_HPP
#define _KEYPADNAV_GEOMETRY_HPP

#include <limits.h>
#include <stddef.h>
#include <stdlib.h>
#include <algorithm>
#include <vector>

// a screen area that can have the focus
struct FocusRect
{
	int x, y, w, h;
};

enum FocusDirection { FOCUS_UP, FOCUS_DOWN, FOCUS_LEFT, FOCUS_RIGHT };

struct FocusCandidate
{
	FocusRect rect;
	bool preferred; // a list, where a page's focus starts
};

namespace KeypadNavGeometry
{

const int NONE = -1;

inline int CenterX(const FocusRect& r)
{
	return r.x + r.w / 2;
}
inline int CenterY(const FocusRect& r)
{
	return r.y + r.h / 2;
}

inline bool Same(const FocusRect& a, const FocusRect& b)
{
	return a.x == b.x && a.y == b.y && a.w == b.w && a.h == b.h;
}

inline int Distance(const FocusRect& a, const FocusRect& b)
{
	return abs(CenterX(a) - CenterX(b)) + abs(CenterY(a) - CenterY(b));
}

// the space between two spans on one axis, 0 if they overlap
inline int SpanGap(int a, int aLength, int b, int bLength)
{
	return std::max(0, std::max(b - (a + aLength), a - (b + bLength)));
}

inline int TravelCost(const FocusRect& from, const FocusRect& to, FocusDirection direction)
{
	int ahead;
	switch (direction) {
	case FOCUS_UP:
		ahead = CenterY(from) - CenterY(to);
		break;
	case FOCUS_DOWN:
		ahead = CenterY(to) - CenterY(from);
		break;
	case FOCUS_LEFT:
		ahead = CenterX(from) - CenterX(to);
		break;
	default:
		ahead = CenterX(to) - CenterX(from);
		break;
	}
	if (ahead <= 0)
		return NONE;

	int gapX = SpanGap(from.x, from.w, to.x, to.w);
	int gapY = SpanGap(from.y, from.h, to.y, to.h);
	if (direction == FOCUS_UP || direction == FOCUS_DOWN) {
		if (gapY == 0 && ahead < std::min(from.h, to.h) / 2)
			return NONE; // the same row
		return gapY * 4 + gapX * 8 + abs(CenterX(from) - CenterX(to));
	}
	if (gapY > 0)
		return NONE; // left and right stay in the row
	return gapX * 4 + abs(CenterY(from) - CenterY(to));
}

inline int Next(const std::vector<FocusCandidate>& areas, const FocusRect& from,
		FocusDirection direction, int screenHeight)
{
	FocusRect start = from;
	for (int wrap = 0; wrap < 2; wrap++) {
		if (wrap) {
			if (direction == FOCUS_DOWN)
				start.y = -2 * start.h;
			else if (direction == FOCUS_UP)
				start.y = screenHeight + start.h;
			else
				break;
		}
		int best = NONE, bestCost = INT_MAX;
		for (size_t i = 0; i < areas.size(); i++) {
			int cost = TravelCost(start, areas[i].rect, direction);
			if (cost != NONE && cost < bestCost) {
				best = i;
				bestCost = cost;
			}
		}
		if (best != NONE)
			return best;
	}
	return NONE;
}

inline int Start(
		const std::vector<FocusCandidate>& areas, const FocusRect& lastUsed, int screenHeight)
{
	if (areas.empty())
		return NONE;

	size_t start = 0;
	for (size_t i = 1; i < areas.size(); i++) {
		const FocusCandidate &a = areas[i], &b = areas[start];
		bool before;
		if (a.preferred != b.preferred)
			before = a.preferred;
		else if ((a.rect.y > 0) != (b.rect.y > 0))
			before = a.rect.y > 0;
		else
			before = a.rect.y != b.rect.y ? a.rect.y < b.rect.y : a.rect.x < b.rect.x;
		if (before)
			start = i;
	}
	if (!areas[start].preferred && lastUsed.y + lastUsed.h < screenHeight / 3) {
		for (size_t i = 0; i < areas.size(); i++) {
			if (Same(areas[i].rect, lastUsed))
				return i;
		}
	}
	return start;
}

} // namespace KeypadNavGeometry

#endif // _KEYPADNAV_GEOMETRY_HPP
