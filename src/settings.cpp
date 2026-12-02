// settings.cpp - input bindings, their names and defaults, and the preferences file (plain "key = value" text)

#include "settings.h"
#include <SDL3/SDL_filesystem.h>
#include <SDL3/SDL_mouse.h>
#include <SDL3/SDL_scancode.h>
#include <SDL3/SDL_keyboard.h>
#include <SDL3/SDL_stdinc.h>
#include <fstream>
#include <iostream>
#include <sstream>

namespace {
struct ActionInfo {
	const char* label;
	const char* id;
	Binding def;
};

// one entry per Action, in enum order
const ActionInfo kActions[kActionCount] = {
	{ "Orbit (drag)",          "orbit_drag",  { BindKind::Mouse, SDL_BUTTON_MIDDLE } },
	{ "Zoom in",               "zoom_in",     { BindKind::Wheel, +1 } },
	{ "Zoom out",              "zoom_out",    { BindKind::Wheel, -1 } },
	{ "Orbit left",            "orbit_left",  { BindKind::Key, SDL_SCANCODE_KP_4 } },
	{ "Orbit right",           "orbit_right", { BindKind::Key, SDL_SCANCODE_KP_6 } },
	{ "Orbit up",              "orbit_up",    { BindKind::Key, SDL_SCANCODE_KP_8 } },
	{ "Orbit down",            "orbit_down",  { BindKind::Key, SDL_SCANCODE_KP_2 } },
	{ "Reset view",            "reset_view",  { BindKind::Key, SDL_SCANCODE_KP_PERIOD } },
};

bool isValidKey(int code) {
	// escape is reserved for cancelling a capture
	return code > SDL_SCANCODE_UNKNOWN && code < SDL_SCANCODE_COUNT && code != SDL_SCANCODE_ESCAPE;
}
}

Binding defaultBinding(Action action) {
	return kActions[(int)action].def;
}

std::array<Binding, kActionCount> defaultBindings() {
	std::array<Binding, kActionCount> b;
	for (int i = 0; i < kActionCount; i++) {
		b[i] = kActions[i].def;
	}
	return b;
}

const char* actionLabel(Action action) {
	return kActions[(int)action].label;
}

const char* actionId(Action action) {
	return kActions[(int)action].id;
}

bool isValidMouseButton(int button) {
	return button >= 1 && button <= 5;
}

std::string mouseButtonName(int button) {
	switch (button) {
	case 1: return "Left mouse button";
	case 2: return "Middle mouse button";
	case 3: return "Right mouse button";
	case 4: return "Mouse button 4";
	case 5: return "Mouse button 5";
	default: return "(none)";
	}
}

bool bindingAllowed(Action action, const Binding& b) {
	if (action == Action::OrbitDrag) {
		return b.kind == BindKind::Mouse && isValidMouseButton(b.code);
	}
	if (b.kind == BindKind::Key) {
		return isValidKey(b.code);
	}
	if (b.kind == BindKind::Wheel) {
		return b.code == 1 || b.code == -1;
	}
	return false;
}

std::string bindingName(const Binding& b) {
	switch (b.kind) {
	case BindKind::Key: {
		std::string name = SDL_GetScancodeName((SDL_Scancode)b.code);
		if (name.empty()) {
			return "Key " + std::to_string(b.code);
		}
		// sdl calls the numeric keypad "Keypad"; the rest of the app says "Numpad"
		if (name.rfind("Keypad ", 0) == 0) {
			name = "Numpad " + name.substr(7);
		}
		return name;
	}
	case BindKind::Mouse:
		return mouseButtonName(b.code);
	case BindKind::Wheel:
		return (b.code > 0) ? "Wheel up" : "Wheel down";
	default:
		return "(none)";
	}
}

bool findAction(const Preferences& prefs, const Binding& input, Action& out) {
	for (int i = 0; i < kActionCount; i++) {
		if (prefs.bindings[i].kind != BindKind::None && prefs.bindings[i] == input) {
			out = (Action)i;
			return true;
		}
	}
	return false;
}

std::vector<Action> conflictsOf(const Preferences& prefs, Action action) {
	std::vector<Action> result;
	const Binding& b = prefs.get(action);
	if (b.kind == BindKind::None) {
		return result;
	}
	for (int i = 0; i < kActionCount; i++) {
		if (i != (int)action && prefs.bindings[i] == b) {
			result.push_back((Action)i);
		}
	}
	return result;
}

std::string preferencesPath() {
	char* dir = SDL_GetPrefPath("MeshViewer", "MeshViewer");
	if (dir == nullptr) {
		return "";
	}
	std::string path = std::string(dir) + "preferences.txt";
	SDL_free(dir);
	return path;
}

// "key", "mouse", "wheel" <-> BindKind
static const char* kindWord(BindKind k) {
	switch (k) {
	case BindKind::Key: return "key";
	case BindKind::Mouse: return "mouse";
	case BindKind::Wheel: return "wheel";
	default: return "none";
	}
}

void writePreferences(std::ostream& out, const Preferences& prefs) {
	out << "# MeshViewer preferences (delete this file to restore defaults)\n";
	out << "# bind.<action> = key <sdl scancode> | mouse <button 1-5> | wheel <1 up, -1 down>\n";
	out << "version = 3\n";
	for (int i = 0; i < kActionCount; i++) {
		const Binding& b = prefs.bindings[i];
		out << "bind." << kActions[i].id << " = " << kindWord(b.kind) << " " << b.code << "   # " << bindingName(b) << "\n";
	}
}

bool readPreferences(std::istream& in, Preferences& prefs) {
	bool sawAnything = false;
	std::string line;
	while (std::getline(in, line)) {
		// strip comment, split at '=', trim both sides
		size_t hash = line.find('#');
		if (hash != std::string::npos) {
			line.erase(hash);
		}
		size_t eq = line.find('=');
		if (eq == std::string::npos) {
			continue;
		}
		auto trim = [](std::string s) {
			size_t a = s.find_first_not_of(" \t\r\n");
			size_t b = s.find_last_not_of(" \t\r\n");
			return (a == std::string::npos) ? std::string() : s.substr(a, b - a + 1);
		};
		std::string key = trim(line.substr(0, eq));
		std::string value = trim(line.substr(eq + 1));
		if (key.empty()) {
			continue;
		}
		sawAnything = true;

		// version 2 files stored only the orbit button
		if (key == "orbit_button") {
			std::istringstream s(value);
			int button = 0;
			if ((s >> button) && isValidMouseButton(button)) {
				prefs.get(Action::OrbitDrag) = Binding{ BindKind::Mouse, button };
			}
			continue;
		}

		// bind.<action id> = <kind> <code>; anything not matching an action, or not allowed for it, is ignored
		if (key.rfind("bind.", 0) != 0) {
			continue;   // version, and keys from older files (sliders, panel flags, ...)
		}
		std::string id = key.substr(5);
		for (int i = 0; i < kActionCount; i++) {
			if (id != kActions[i].id) {
				continue;
			}
			std::istringstream s(value);
			std::string word;
			int code = 0;
			if (!(s >> word >> code)) {
				break;
			}
			Binding b;
			b.kind = (word == "key") ? BindKind::Key : (word == "mouse") ? BindKind::Mouse : (word == "wheel") ? BindKind::Wheel : BindKind::None;
			b.code = code;
			if (bindingAllowed((Action)i, b)) {
				prefs.bindings[i] = b;
			}
			break;
		}
	}
	return sawAnything;
}

bool loadPreferences(Preferences& prefs) {
	std::string path = preferencesPath();
	if (path.empty()) {
		return false;
	}
	std::ifstream file(path);
	if (!file) {
		return false;
	}
	return readPreferences(file, prefs);
}

bool savePreferences(const Preferences& prefs) {
	std::string path = preferencesPath();
	if (path.empty()) {
		return false;
	}
	std::ofstream file(path, std::ios::trunc);
	if (!file) {
		std::cerr << "could not write preferences: " << path << "\n";
		return false;
	}
	writePreferences(file, prefs);
	return true;
}
