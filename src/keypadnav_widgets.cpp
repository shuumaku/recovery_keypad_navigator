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

// The focusable areas of TWRP's pages and GUI objects

#include <linux/input.h>
#include <stdlib.h>
#include <algorithm>
#include <string>
#include <vector>

#include "../twcommon.h"
#include "rapidxml.hpp"
#include "objects.hpp"
#include "../data.hpp"
#include "keypadnav.hpp"

void Page::GetFocusTargets(std::vector<FocusTarget>& targets)
{
	std::vector<FocusRect> areas;
	for (size_t i = 0; i < mActions.size(); i++) {
		areas.clear();
		mActions[i]->GetFocusAreas(areas);

		// Later objects are on top and get the touches of what they cover
		for (size_t area = 0; area < areas.size(); area++) {
			const FocusRect& top = areas[area];
			size_t kept = 0;
			for (size_t t = 0; t < targets.size(); t++) {
				int x = targets[t].rect.x + targets[t].rect.w / 2;
				int y = targets[t].rect.y + targets[t].rect.h / 2;
				bool covered = targets[t].object != mActions[i] && x >= top.x &&
							   x < top.x + top.w && y >= top.y && y < top.y + top.h;
				if (!covered)
					targets[kept++] = targets[t];
			}
			targets.resize(kept);

			FocusTarget target = {mActions[i], top};
			targets.push_back(target);
		}
	}
}

Page* PageSet::GetFocusPage() const
{
	return mOverlays.empty() ? mCurrentPage : mOverlays.back();
}

Page* PageManager::GetFocusPage()
{
	return mCurrentSet ? mCurrentSet->GetFocusPage() : NULL;
}

void GUIScrollList::GetFocusAreas(std::vector<FocusRect>& areas)
{
	if (!isConditionTrue())
		return;

	// A read-only list takes the focus to be scrolled
	if (allowSelection ? GetItemCount() > 0 : GetItemCount() > (size_t)GetDisplayItemCount())
		AddActionFocusArea(areas);
}

FocusRect GUIScrollList::GetFocusHighlight(const FocusRect& area)
{
	if (!allowSelection)
		return area;

	// The list can scroll or change its items without the focus moving
	size_t first = firstDisplayedItem + (y_offset < 0 ? 1 : 0);
	size_t last = std::min(first + GetDisplayItemCount(), GetItemCount()) - 1;
	focusedItem = std::min(std::max(focusedItem, first), last);

	int listY = mRenderY + mHeaderH;
	int itemY = listY + y_offset + ((int)focusedItem - firstDisplayedItem) * actualItemHeight;
	int top = std::max(itemY, listY);
	int bottom = std::min(itemY + actualItemHeight, mRenderY + mRenderH);
	FocusRect item = {mRenderX, top, mRenderW, bottom - top};
	return item;
}

void GUIScrollList::FocusEnter(int direction)
{
	size_t lines = GetDisplayItemCount();
	focusedItem = firstDisplayedItem;
	if (direction < 0)
		focusedItem += std::max(lines, (size_t)1) - 1;
}

bool GUIScrollList::FocusKey(int key)
{
	if (key != KEY_UP && key != KEY_DOWN)
		return false;

	if (allowSelection) {
		if (key == KEY_UP ? focusedItem == 0 : focusedItem + 1 >= GetItemCount())
			return false;
		focusedItem += (key == KEY_UP) ? -1 : 1;
		SetVisibleListLocation(focusedItem);
		return true;
	}

	const int scrollLines = 3;
	int oldItem = firstDisplayedItem, oldOffset = y_offset;
	for (int i = 0; i < scrollLines; i++) {
		y_offset += (key == KEY_UP) ? actualItemHeight : -actualItemHeight;
		HandleScrolling();
	}
	mUpdate = 1;
	return firstDisplayedItem != oldItem || y_offset != oldOffset;
}

void GUIConsole::GetFocusAreas(std::vector<FocusRect>& areas)
{
	if (!mSlideout || mSlideoutState == visible)
		GUIScrollList::GetFocusAreas(areas);
}

bool GUIConsole::FocusKey(int key)
{
	if (key == KEY_UP)
		scrollToEnd = false;
	return GUIScrollList::FocusKey(key);
}

void GUIKeyboard::GetFocusAreas(std::vector<FocusRect>& areas)
{
	if (!isConditionTrue())
		return;

	Layout& lay = layouts[currentLayout - 1];
	int rowStart = 0;
	for (int row = 0; row < MAX_KEYBOARD_ROWS; ++row) {
		int rowEnd = lay.row_end_y[row];
		int keyStart = 0;
		for (int col = 0; col < MAX_KEYBOARD_KEYS && rowEnd > rowStart; ++col) {
			const Key& key = lay.keys[row][col];
			if (key.end_x > keyStart && (key.key != 0 || key.layout != 0)) {
				FocusRect area = {mRenderX + keyStart, mRenderY + rowStart, key.end_x - keyStart,
						rowEnd - rowStart};
				areas.push_back(area);
			}
			keyStart = key.end_x;
		}
		rowStart = rowEnd;
	}
}

bool GUISliderValue::FocusKey(int key)
{
	if (key != KEY_LEFT && key != KEY_RIGHT)
		return false;

	int step = std::max(1, abs(mMax - mMin) / 20);
	int newVal = mValue + (key == KEY_LEFT ? -step : step);
	newVal = std::min(std::max(newVal, mMin), mMax);
	if (newVal != mValue) {
		mValue = newVal;
		mValuePct = pctFromValue(mValue);
		mRendered = false;
		if (!mVariable.empty())
			DataManager::SetValue(mVariable, mValue);
		if (mAction)
			mAction->doActions();
	}
	return true;
}

bool GUIInput::FocusKey(int key)
{
	if (key != KEY_LEFT && key != KEY_RIGHT)
		return false;
	return NotifyKey(key, true) == 0;
}
