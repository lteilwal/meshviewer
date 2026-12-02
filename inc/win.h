// sdl app and window management
#pragma once
#include "mesh.h"
#include <SDL3/SDL.h>
#include "renderdata.h"
#include "settings.h"
#include "input.h"
#include "gui.h"
#include "viewport.h"
#include "benchmark.h"

// main sdl application controller
class SDLApp {
public:
	bool mrunning = false;
	SDL_Window* mwin = nullptr;
	SDL_Renderer* mren = nullptr;
	SDL_Event event;// for keystrokes
	Mesh mesh;// vertices and edges
	rData renData;// performance metrics, camera, compute mode, rotate flag
	Preferences prefs;// input binding of each camera operation (persisted)
	InputState inputState;// mouse orbit in progress
	Gui gui;// toolbar, info and settings windows
	BenchmarkReport benchmarkReport;// results of the last benchmark run (shown in info)
	ViewportRect viewport;// area of the window that holds the 3d scene

	// frame counter for periodic profiler output
	int frameCount = 0;

	// launch application window
	int launchWindow();
	// start main loop
	void runTick();
	void Input();
	void Update();
	void Render();

private:
	InputContext makeInputContext();
	bool needInitialReset = true;   // frame the model once the first viewport size is known
};
