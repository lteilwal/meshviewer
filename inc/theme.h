/*
 * theme.h - Gruvbox Dark Hard colour palette shared by the gui and the viewport
 *
 * plain rgb constants only (no sdl or imgui types) so both layers can use them.
 * gui.cpp turns them into the imgui style, win.cpp uses them for the viewport
 * background and the wireframe colour.
 */

#pragma once

struct Rgb {
	unsigned char r, g, b;
};

namespace theme {
	// backgrounds (darkest to lightest)
	constexpr Rgb bg0Hard = { 29, 32, 33 };    // #1d2021 viewport and window background
	constexpr Rgb bg0 = { 40, 40, 40 };        // #282828 panels
	constexpr Rgb bg1 = { 60, 56, 54 };        // #3c3836 frames, buttons
	constexpr Rgb bg2 = { 80, 73, 69 };        // #504945 hovered frames
	constexpr Rgb bg3 = { 102, 92, 84 };       // #665c54 active frames

	// foregrounds
	constexpr Rgb fg = { 235, 219, 178 };      // #ebdbb2 cream text
	constexpr Rgb fgDim = { 168, 153, 132 };   // #a89984 secondary text
	constexpr Rgb gray = { 146, 131, 116 };    // #928374 disabled text

	// accents
	constexpr Rgb bronze = { 181, 118, 20 };   // #b57614 separators and borders
	constexpr Rgb amber = { 215, 153, 33 };    // #d79921 selection
	constexpr Rgb yellow = { 250, 189, 47 };   // #fabd2f highlights
	constexpr Rgb orange = { 254, 128, 25 };   // #fe8019
	constexpr Rgb red = { 251, 73, 52 };       // #fb4934 warnings
	constexpr Rgb green = { 184, 187, 38 };    // #b8bb26 on states
}
