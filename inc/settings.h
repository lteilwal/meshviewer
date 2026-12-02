/*
 * settings.h - user preferences (input bindings) and their persistence
 *
 * what this file does:
 * 1. lists the existing camera operations (actions) and the one input bound to each
 * 2. gives the default inputs, readable names and conflict checks used by the settings window
 * 3. saves the bindings to a small text file in the per-user preferences folder and loads them back
 *
 * independent of the camera, renderer and gui.
 */

#pragma once
#include <array>
#include <iosfwd>
#include <string>
#include <vector>

// the existing camera operations that have an input. the order is the order shown in settings and,
// when two actions share an input, the first one in this list wins
enum class Action {
	OrbitDrag,    // hold a mouse button and drag
	ZoomIn,
	ZoomOut,
	OrbitLeft,
	OrbitRight,
	OrbitUp,
	OrbitDown,
	ResetView,
	Count
};
constexpr int kActionCount = (int)Action::Count;

// kind of input: a keyboard key (sdl scancode), a mouse button (sdl button number) or a wheel direction (+1 up, -1 down)
enum class BindKind { None, Key, Mouse, Wheel };

struct Binding {
	BindKind kind = BindKind::None;
	int code = 0;
	bool operator==(const Binding& o) const { return kind == o.kind && code == o.code; }
	bool operator!=(const Binding& o) const { return !(*this == o); }
};

// the default input of each action (middle-drag orbit, wheel zoom, numpad 4/6/8/2 orbit, numpad . reset)
Binding defaultBinding(Action action);
std::array<Binding, kActionCount> defaultBindings();

struct Preferences {
	// one input per action, indexed by (int)Action
	std::array<Binding, kActionCount> bindings = defaultBindings();

	const Binding& get(Action a) const { return bindings[(int)a]; }
	Binding& get(Action a) { return bindings[(int)a]; }
};

// label shown in settings ("Orbit left") and id used in the preferences file ("orbit_left")
const char* actionLabel(Action action);
const char* actionId(Action action);

// orbit (drag) takes a mouse button; every other action takes a key or a wheel direction
bool bindingAllowed(Action action, const Binding& binding);

// readable input name such as "Numpad 4", "Middle mouse button", "Wheel up"
std::string bindingName(const Binding& binding);

// true for the sdl mouse button numbers that can be bound (1..5)
bool isValidMouseButton(int button);
std::string mouseButtonName(int button);

// first action bound to this input, in Action order. false if none
bool findAction(const Preferences& prefs, const Binding& input, Action& out);

// other actions bound to the same input as this one
std::vector<Action> conflictsOf(const Preferences& prefs, Action action);

// full path of the preferences file ("" if the folder cannot be determined)
std::string preferencesPath();

// stream versions (used by the file versions and by tests). read returns false if no recognisable data was found.
// unknown keys and invalid values are ignored, so an old or damaged file never breaks startup.
bool readPreferences(std::istream& in, Preferences& prefs);
void writePreferences(std::ostream& out, const Preferences& prefs);

// load from / save to preferencesPath(). load keeps the defaults already in prefs if there is no file
bool loadPreferences(Preferences& prefs);
bool savePreferences(const Preferences& prefs);
