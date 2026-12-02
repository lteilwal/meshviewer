// gui.cpp - dear imgui toolbar, info and settings windows, gruvbox dark hard theme, orbit-button capture

#include "gui.h"
#include "settings.h"
#include "theme.h"
#include <imgui.h>
#include <imgui_impl_sdl3.h>
#include <imgui_impl_sdlrenderer3.h>
#include <algorithm>
#include <cfloat>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <string>
#include <vector>

namespace {

ImVec4 col(const Rgb& c, float alpha = 1.0f) {
	return ImVec4(c.r / 255.0f, c.g / 255.0f, c.b / 255.0f, alpha);
}

// gruvbox dark hard: charcoal backgrounds, warm grey panels, bronze separators, cream text, amber highlights
void applyTheme() {
	ImGuiStyle& s = ImGui::GetStyle();
	s.WindowRounding = 0.0f;
	s.ChildRounding = 0.0f;
	s.FrameRounding = 2.0f;
	s.PopupRounding = 2.0f;
	s.GrabRounding = 2.0f;
	s.ScrollbarRounding = 2.0f;
	s.WindowBorderSize = 1.0f;
	s.FrameBorderSize = 0.0f;
	s.PopupBorderSize = 1.0f;
	s.WindowPadding = ImVec2(10.0f, 8.0f);
	s.FramePadding = ImVec2(6.0f, 4.0f);
	s.ItemSpacing = ImVec2(6.0f, 6.0f);
	s.ItemInnerSpacing = ImVec2(6.0f, 4.0f);
	s.ScrollbarSize = 12.0f;
	s.GrabMinSize = 10.0f;
	s.SeparatorTextBorderSize = 1.0f;
	s.WindowMenuButtonPosition = ImGuiDir_None;

	ImVec4* c = s.Colors;
	c[ImGuiCol_Text] = col(theme::fg);
	c[ImGuiCol_TextDisabled] = col(theme::gray);
	c[ImGuiCol_WindowBg] = col(theme::bg0);
	c[ImGuiCol_ChildBg] = col(theme::bg0Hard);
	c[ImGuiCol_PopupBg] = col(theme::bg0Hard);
	c[ImGuiCol_Border] = col(theme::bronze, 0.75f);
	c[ImGuiCol_BorderShadow] = ImVec4(0, 0, 0, 0);
	c[ImGuiCol_FrameBg] = col(theme::bg1);
	c[ImGuiCol_FrameBgHovered] = col(theme::bg2);
	c[ImGuiCol_FrameBgActive] = col(theme::bg3);
	c[ImGuiCol_TitleBg] = col(theme::bg0Hard);
	c[ImGuiCol_TitleBgActive] = col(theme::bg0Hard);
	c[ImGuiCol_TitleBgCollapsed] = col(theme::bg0Hard);
	c[ImGuiCol_MenuBarBg] = col(theme::bg0);
	c[ImGuiCol_ScrollbarBg] = col(theme::bg0Hard);
	c[ImGuiCol_ScrollbarGrab] = col(theme::bg3);
	c[ImGuiCol_ScrollbarGrabHovered] = col(theme::gray);
	c[ImGuiCol_ScrollbarGrabActive] = col(theme::amber);
	c[ImGuiCol_CheckMark] = col(theme::yellow);
	c[ImGuiCol_SliderGrab] = col(theme::amber);
	c[ImGuiCol_SliderGrabActive] = col(theme::yellow);
	c[ImGuiCol_Button] = col(theme::bg1);
	c[ImGuiCol_ButtonHovered] = col(theme::bg2);
	c[ImGuiCol_ButtonActive] = col(theme::amber);
	c[ImGuiCol_Header] = col(theme::bg1);
	c[ImGuiCol_HeaderHovered] = col(theme::bg2);
	c[ImGuiCol_HeaderActive] = col(theme::bg3);
	c[ImGuiCol_Separator] = col(theme::bronze, 0.8f);
	c[ImGuiCol_SeparatorHovered] = col(theme::amber);
	c[ImGuiCol_SeparatorActive] = col(theme::yellow);
	c[ImGuiCol_ResizeGrip] = col(theme::bg3);
	c[ImGuiCol_ResizeGripHovered] = col(theme::amber);
	c[ImGuiCol_ResizeGripActive] = col(theme::yellow);
	c[ImGuiCol_Tab] = col(theme::bg1);
	c[ImGuiCol_TabHovered] = col(theme::amber);
	c[ImGuiCol_TabSelected] = col(theme::bg3);
	c[ImGuiCol_TabSelectedOverline] = col(theme::yellow);
	c[ImGuiCol_TabDimmed] = col(theme::bg0);
	c[ImGuiCol_TabDimmedSelected] = col(theme::bg2);
	c[ImGuiCol_TabDimmedSelectedOverline] = col(theme::bronze);
	c[ImGuiCol_PlotLines] = col(theme::amber);
	c[ImGuiCol_PlotLinesHovered] = col(theme::yellow);
	c[ImGuiCol_PlotHistogram] = col(theme::amber);
	c[ImGuiCol_PlotHistogramHovered] = col(theme::yellow);
	c[ImGuiCol_TableHeaderBg] = col(theme::bg1);
	c[ImGuiCol_TableBorderStrong] = col(theme::bronze, 0.75f);
	c[ImGuiCol_TableBorderLight] = col(theme::bg2);
	c[ImGuiCol_TableRowBg] = ImVec4(0, 0, 0, 0);
	c[ImGuiCol_TableRowBgAlt] = col(theme::bg1, 0.35f);
	c[ImGuiCol_TextLink] = col(theme::yellow);
	c[ImGuiCol_TextSelectedBg] = col(theme::amber, 0.40f);
	c[ImGuiCol_DragDropTarget] = col(theme::yellow);
	c[ImGuiCol_NavCursor] = col(theme::yellow);
	c[ImGuiCol_NavWindowingHighlight] = col(theme::fg, 0.7f);
	c[ImGuiCol_NavWindowingDimBg] = ImVec4(0, 0, 0, 0.5f);
	c[ImGuiCol_ModalWindowDimBg] = ImVec4(0, 0, 0, 0.5f);
}

// a monospace font gives the cream-on-charcoal editor look. falls back to imgui's built-in
// (also monospace) font if the system font is missing.
void loadFont() {
	ImGuiIO& io = ImGui::GetIO();
	const char* candidates[] = {
		"C:/Windows/Fonts/consola.ttf",
		"C:/Windows/Fonts/lucon.ttf",
		"/usr/share/fonts/truetype/dejavu/DejaVuSansMono.ttf",
		"/System/Library/Fonts/Menlo.ttc",
	};
	for (const char* path : candidates) {
		if (io.Fonts->AddFontFromFileTTF(path, 15.0f) != nullptr) {
			return;
		}
	}
	io.Fonts->AddFontDefault();
}

// a button that shows an on/off state (amber when on). returns true when clicked and flips *value
bool toggleButton(const char* label, bool* value) {
	bool on = *value;
	if (on) {
		ImGui::PushStyleColor(ImGuiCol_Button, col(theme::amber));
		ImGui::PushStyleColor(ImGuiCol_ButtonHovered, col(theme::yellow));
		ImGui::PushStyleColor(ImGuiCol_ButtonActive, col(theme::orange));
		ImGui::PushStyleColor(ImGuiCol_Text, col(theme::bg0Hard));
	}
	bool clicked = ImGui::Button(label);
	if (on) {
		ImGui::PopStyleColor(4);
	}
	if (clicked) {
		*value = !*value;
	}
	return clicked;
}

void tooltip(const char* text) {
	if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayShort)) {
		ImGui::SetTooltip("%s", text);
	}
}

// dim wrapped explanatory text
void note(const char* text) {
	ImGui::PushStyleColor(ImGuiCol_Text, col(theme::gray));
	ImGui::TextWrapped("%s", text);
	ImGui::PopStyleColor();
}

void labelValue(const char* label, const char* fmt, ...) {
	ImGui::TextColored(col(theme::fgDim), "%s", label);
	ImGui::SameLine(150.0f);
	va_list args;
	va_start(args, fmt);
	ImGui::TextV(fmt, args);
	va_end(args);
}

} // namespace

namespace {
const float kInfoWidth = 460.0f;      // info window width (fixed so the layout never jumps)
const float kSettingsWidth = 420.0f;  // settings window width (info + settings fit the 900 px minimum window)
const float kMargin = 8.0f;           // gap between the toolbar / windows / window edge
const float kInfoMaxHeightFraction = 0.62f;   // info window height limit, as a fraction of the window height
}

bool Gui::init(SDL_Window* window, SDL_Renderer* renderer) {
	IMGUI_CHECKVERSION();
	ImGui::CreateContext();
	ImGuiIO& io = ImGui::GetIO();
	io.IniFilename = nullptr;   // window layout is fixed; the only saved state is our own preferences file
	// keyboard navigation of the windows is left off so clicking a widget never swallows the numpad keys

	loadFont();
	applyTheme();

	if (!ImGui_ImplSDL3_InitForSDLRenderer(window, renderer)) {
		return false;
	}
	if (!ImGui_ImplSDLRenderer3_Init(renderer)) {
		return false;
	}
	initialised_ = true;
	return true;
}

void Gui::shutdown() {
	if (!initialised_) {
		return;
	}
	ImGui_ImplSDLRenderer3_Shutdown();
	ImGui_ImplSDL3_Shutdown();
	ImGui::DestroyContext();
	initialised_ = false;
}

void Gui::processEvent(const SDL_Event& event) {
	ImGui_ImplSDL3_ProcessEvent(&event);
}

bool Gui::wantsMouse() const {
	return initialised_ && ImGui::GetIO().WantCaptureMouse;
}

bool Gui::wantsKeyboard() const {
	return initialised_ && (ImGui::GetIO().WantCaptureKeyboard || captureAction_ >= 0);
}

bool Gui::takePreferencesChanged() {
	bool changed = prefsChanged_;
	prefsChanged_ = false;
	return changed;
}

ViewportRect Gui::build(rData& rd, Preferences& prefs, const Mesh& mesh, const BenchmarkReport& benchmark) {
	ImGui_ImplSDLRenderer3_NewFrame();
	ImGui_ImplSDL3_NewFrame();
	ImGui::NewFrame();

	const ImGuiStyle& style = ImGui::GetStyle();
	const float W = ImGui::GetIO().DisplaySize.x;
	const float H = ImGui::GetIO().DisplaySize.y;
	const float toolbarH = ImGui::GetFontSize() + style.FramePadding.y * 2.0f + style.WindowPadding.y * 2.0f;

	drawToolbar(rd, W, toolbarH);

	// small floating windows over the viewport's top-left corner (settings sits to the right of info).
	// info is capped at kInfoMaxHeightFraction of the window height and scrolls past that, so it never covers
	// the whole left side of the viewport
	float top = toolbarH + kMargin;
	float maxHeight = std::max(std::min(H - top - kMargin, H * kInfoMaxHeightFraction), 100.0f);
	if (showInfo_) {
		drawInfo(rd, mesh, benchmark, kMargin, top, maxHeight);
	}
	if (showSettings_) {
		float x = showInfo_ ? kMargin + kInfoWidth + kMargin : kMargin;
		drawSettings(prefs, x, top);
	}
	if (!showSettings_) {
		captureAction_ = -1;   // closing the window cancels a capture in progress
	}

	// the viewport is everything below the toolbar; the floating windows sit on top of it
	ViewportRect vp;
	vp.x = 0.0f;
	vp.y = std::floor(toolbarH);
	vp.w = std::max(std::floor(W), 1.0f);
	vp.h = std::max(std::floor(H - toolbarH), 1.0f);
	return vp;
}

void Gui::render(SDL_Renderer* renderer) {
	ImGui::Render();
	ImGui_ImplSDLRenderer3_RenderDrawData(ImGui::GetDrawData(), renderer);
}

void Gui::drawToolbar(rData& rd, float width, float height) {
	ImGui::SetNextWindowPos(ImVec2(0.0f, 0.0f));
	ImGui::SetNextWindowSize(ImVec2(width, height));
	ImGuiWindowFlags flags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings |
		ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse;
	ImGui::PushStyleColor(ImGuiCol_WindowBg, col(theme::bg0));
	ImGui::Begin("##toolbar", nullptr, flags);

	toggleButton("Rotate", &rd.continuousRotation);
	tooltip("Orbit the camera around the object automatically. Any manual navigation turns it off.");
	ImGui::SameLine();

	bool gpu = (rd.mode == computeMode::GPU);
	if (toggleButton(gpu ? "Compute: CUDA" : "Compute: CPU", &gpu)) {
		rd.mode = gpu ? computeMode::GPU : computeMode::CPU;
	}
	tooltip("Transform the vertices on the CPU or with the CUDA kernel");
	ImGui::SameLine();

	toggleButton("Info", &showInfo_);
	tooltip("Mesh information, profiler and benchmark");
	ImGui::SameLine();
	toggleButton("Settings", &showSettings_);
	tooltip("Camera controls: see and change the inputs");

	ImGui::End();
	ImGui::PopStyleColor();
}

void Gui::drawInfo(rData& rd, const Mesh& mesh, const BenchmarkReport& benchmark, float x, float y, float maxHeight) {
	ImGui::SetNextWindowPos(ImVec2(x, y));
	ImGui::SetNextWindowSizeConstraints(ImVec2(kInfoWidth, 0.0f), ImVec2(kInfoWidth, maxHeight));
	ImGuiWindowFlags flags = ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoCollapse |
		ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_AlwaysAutoResize;
	if (!ImGui::Begin("Info", &showInfo_, flags)) {
		ImGui::End();
		return;
	}

	// ---- mesh information
	if (ImGui::CollapsingHeader("Mesh", ImGuiTreeNodeFlags_DefaultOpen)) {
		if (mesh.verts.empty()) {
			ImGui::TextColored(col(theme::orange), "No mesh loaded");
			ImGui::TextWrapped("mesh.obj was not found or contained no vertices. Run the program from the folder that contains mesh.obj.");
		}
		else {
			labelValue("Source", "%s", mesh.sourceName.c_str());
			// counts, two per row to keep the window short
			if (ImGui::BeginTable("counts", 4, ImGuiTableFlags_SizingStretchProp)) {
				const char* names[6] = { "Vertices", "Edges", "Faces", "Triangles", "UV coords", "Normals" };
				const int values[6] = { (int)mesh.verts.size(), (int)mesh.edges.size(), mesh.faceCount, mesh.triangleCount, mesh.uvCount, mesh.normalCount };
				for (int i = 0; i < 6; i++) {
					if (i % 2 == 0) {
						ImGui::TableNextRow();
					}
					ImGui::TableNextColumn(); ImGui::TextColored(col(theme::fgDim), "%s", names[i]);
					ImGui::TableNextColumn(); ImGui::Text("%d", values[i]);
				}
				ImGui::EndTable();
			}
			if (mesh.skippedFaces > 0) {
				ImGui::TextColored(col(theme::red), "Skipped invalid faces: %d", mesh.skippedFaces);
			}
			char text[200];
			std::snprintf(text, sizeof(text), "Edges are unique: shared edges are merged (%d outline edges before merging). UVs and normals are counted only; they are not used for rendering.", mesh.edgesBeforeDedupe);
			note(text);

			Point3D size = mesh.size();
			if (ImGui::BeginTable("bbox", 4, ImGuiTableFlags_SizingStretchProp | ImGuiTableFlags_RowBg)) {
				ImGui::TableSetupColumn("Bounds", ImGuiTableColumnFlags_WidthFixed, 60.0f);
				ImGui::TableSetupColumn("Min");
				ImGui::TableSetupColumn("Max");
				ImGui::TableSetupColumn("Size");
				ImGui::TableHeadersRow();
				const char* names[3] = { "X", "Y", "Z" };
				const float mins[3] = { mesh.boundsMin.x, mesh.boundsMin.y, mesh.boundsMin.z };
				const float maxs[3] = { mesh.boundsMax.x, mesh.boundsMax.y, mesh.boundsMax.z };
				const float sizes[3] = { size.x, size.y, size.z };
				for (int i = 0; i < 3; i++) {
					ImGui::TableNextRow();
					ImGui::TableNextColumn(); ImGui::TextColored(col(theme::fgDim), "%s", names[i]);
					ImGui::TableNextColumn(); ImGui::Text("%.3f", mins[i]);
					ImGui::TableNextColumn(); ImGui::Text("%.3f", maxs[i]);
					ImGui::TableNextColumn(); ImGui::Text("%.3f", sizes[i]);
				}
				ImGui::EndTable();
			}
			labelValue("Radius", "%.3f", mesh.boundRadius);
			note("Radius = distance from the origin to the farthest vertex. Reset view uses it to fit the whole model.");
		}
	}

	// ---- profiler (values measured by the main loop every frame)
	if (ImGui::CollapsingHeader("Profiler", ImGuiTreeNodeFlags_DefaultOpen)) {
		labelValue("FPS", "%.1f", rd.fps);
		labelValue("Frame time", "%.2f ms", rd.frameTimeMs);
		labelValue("Transform", "%.3f ms (%s)", rd.transformTimeMs, rd.mode == computeMode::GPU ? "CUDA" : "CPU");
		labelValue("Draw", "%.2f ms", rd.drawTimeMs);
		if (rd.mode == computeMode::GPU) {
			labelValue("  H->D copy", "%.3f ms", rd.gpuH2DMs);
			labelValue("  Kernel", "%.3f ms", rd.gpuKernelMs);
			labelValue("  D->H copy", "%.3f ms", rd.gpuD2HMs);
		}
	}

	// ---- benchmark (runs after this frame; the window pauses while it runs)
	if (ImGui::CollapsingHeader("Benchmark", ImGuiTreeNodeFlags_DefaultOpen)) {
		ImGui::BeginDisabled(rd.runBenchmarkRequested);
		if (ImGui::Button("Run benchmark")) {
			rd.runBenchmarkRequested = true;
		}
		ImGui::EndDisabled();
		ImGui::SameLine();
		if (rd.runBenchmarkRequested) {
			ImGui::TextColored(col(theme::yellow), "Running... (window pauses)");
		}
		else if (benchmark.valid) {
			ImGui::TextColored(col(theme::fgDim), "%d iterations, viewport %dx%d", benchmark.iterations, benchmark.viewportW, benchmark.viewportH);
		}
		else {
			ImGui::TextColored(col(theme::fgDim), "not run yet");
		}

		if (benchmark.valid) {
			ImGuiTableFlags tf = ImGuiTableFlags_ScrollX | ImGuiTableFlags_ScrollY | ImGuiTableFlags_RowBg |
				ImGuiTableFlags_BordersInnerV | ImGuiTableFlags_SizingFixedFit;
			if (ImGui::BeginTable("bench", 9, tf, ImVec2(0.0f, 170.0f))) {
				ImGui::TableSetupScrollFreeze(1, 1);
				ImGui::TableSetupColumn("Workload");
				ImGui::TableSetupColumn("Vertices");
				ImGui::TableSetupColumn("CPU ms");
				ImGui::TableSetupColumn("GPU ms");
				ImGui::TableSetupColumn("H->D");
				ImGui::TableSetupColumn("Kernel");
				ImGui::TableSetupColumn("D->H");
				ImGui::TableSetupColumn("Kernel x");
				ImGui::TableSetupColumn("Total x");
				ImGui::TableHeadersRow();
				for (const BenchmarkRow& r : benchmark.rows) {
					ImGui::TableNextRow();
					ImGui::TableNextColumn(); ImGui::TextUnformatted(r.label.c_str());
					ImGui::TableNextColumn(); ImGui::Text("%d", r.vertices);
					ImGui::TableNextColumn(); ImGui::Text("%.3f", r.cpuMs);
					ImGui::TableNextColumn(); ImGui::Text("%.3f", r.gpuTotalMs);
					ImGui::TableNextColumn(); ImGui::Text("%.3f", r.h2dMs);
					ImGui::TableNextColumn(); ImGui::Text("%.3f", r.kernelMs);
					ImGui::TableNextColumn(); ImGui::Text("%.3f", r.d2hMs);
					ImGui::TableNextColumn(); ImGui::Text("%.2f", r.kernelSpeedup);
					ImGui::TableNextColumn();
					ImGui::TextColored(col(r.totalSpeedup >= 1.0f ? theme::green : theme::fg), "%.2f", r.totalSpeedup);
				}
				ImGui::EndTable();
			}
			note("GPU ms = H->D + kernel + D->H. Kernel x = CPU / kernel; Total x = CPU / GPU ms (green when CUDA wins end-to-end).");
		}
		else {
			note("Times the CPU loop against the CUDA kernel for the loaded mesh and synthetic sizes up to 500K vertices.");
		}
	}

	ImGui::End();
}

void Gui::drawSettings(Preferences& prefs, float x, float y) {
	ImGui::SetNextWindowPos(ImVec2(x, y));
	ImGui::SetNextWindowSizeConstraints(ImVec2(kSettingsWidth, 0.0f), ImVec2(kSettingsWidth, FLT_MAX));
	ImGuiWindowFlags flags = ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoCollapse |
		ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_AlwaysAutoResize;
	if (!ImGui::Begin("Settings", &showSettings_, flags)) {
		ImGui::End();
		return;
	}

	note("Camera controls. Click an input, then press the new one (Esc cancels).");

	// one row per existing operation: name | current input (click to change) | reset to default
	if (ImGui::BeginTable("bindings", 3, ImGuiTableFlags_SizingFixedFit | ImGuiTableFlags_RowBg)) {
		ImGui::TableSetupColumn("Operation", ImGuiTableColumnFlags_WidthFixed);
		ImGui::TableSetupColumn("Input", ImGuiTableColumnFlags_WidthStretch);
		ImGui::TableSetupColumn("", ImGuiTableColumnFlags_WidthFixed);
		ImGui::TableHeadersRow();
		for (int i = 0; i < kActionCount; i++) {
			const Action action = (Action)i;
			const bool isDrag = (action == Action::OrbitDrag);
			ImGui::PushID(i);
			ImGui::TableNextRow();

			ImGui::TableNextColumn();
			ImGui::AlignTextToFramePadding();
			ImGui::TextUnformatted(actionLabel(action));

			ImGui::TableNextColumn();
			// latch the state: clicking the button changes captureAction_ between the push and the pop below
			const bool highlighted = (captureAction_ == i);
			const bool conflict = !conflictsOf(prefs, action).empty();
			std::string label = highlighted ? std::string(isDrag ? "Press a mouse button..." : "Press a key or wheel...")
			                                : bindingName(prefs.get(action));
			int pushed = 0;
			if (highlighted) {
				ImGui::PushStyleColor(ImGuiCol_Button, col(theme::amber));
				ImGui::PushStyleColor(ImGuiCol_ButtonHovered, col(theme::amber));
				ImGui::PushStyleColor(ImGuiCol_ButtonActive, col(theme::amber));
				ImGui::PushStyleColor(ImGuiCol_Text, col(theme::bg0Hard));
				pushed = 4;
			}
			else if (conflict) {
				ImGui::PushStyleColor(ImGuiCol_Text, col(theme::red));
				pushed = 1;
			}
			if (ImGui::Button(label.c_str(), ImVec2(-FLT_MIN, 0.0f)) && !highlighted) {
				captureAction_ = i;   // the next input pressed becomes this action's binding
			}
			ImGui::PopStyleColor(pushed);
			tooltip(isDrag ? "Click, then press the mouse button to hold while dragging to orbit"
			               : "Click, then press a key or turn the mouse wheel");

			ImGui::TableNextColumn();
			const Binding def = defaultBinding(action);
			ImGui::BeginDisabled(prefs.get(action) == def);
			if (ImGui::SmallButton("Reset")) {
				prefs.get(action) = def;
				prefsChanged_ = true;
			}
			ImGui::EndDisabled();
			if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled)) {
				ImGui::SetTooltip("Default: %s", bindingName(def).c_str());
			}
			ImGui::PopID();
		}
		ImGui::EndTable();
	}

	// conflicts: each shared input once, naming the action that wins (the first in the list)
	ImGui::PushTextWrapPos(0.0f);
	for (int i = 0; i < kActionCount; i++) {
		for (int j = i + 1; j < kActionCount; j++) {
			if (prefs.bindings[i].kind != BindKind::None && prefs.bindings[i] == prefs.bindings[j]) {
				ImGui::TextColored(col(theme::red), "%s and %s both use %s; %s is used.", actionLabel((Action)i),
					actionLabel((Action)j), bindingName(prefs.bindings[i]).c_str(), actionLabel((Action)i));
			}
		}
	}
	ImGui::PopTextWrapPos();

	ImGui::BeginDisabled(prefs.bindings == defaultBindings());
	if (ImGui::Button("Reset all")) {
		prefs.bindings = defaultBindings();
		prefsChanged_ = true;
	}
	ImGui::EndDisabled();

	ImGui::End();
}

void Gui::captureEvent(const SDL_Event& event, Preferences& prefs) {
	if (captureAction_ < 0) {
		return;
	}
	const Action action = (Action)captureAction_;
	if (event.type == SDL_EVENT_KEY_DOWN && event.key.scancode == SDL_SCANCODE_ESCAPE) {
		captureAction_ = -1;   // cancel, keep the old binding
		return;
	}

	// orbit (drag) takes a mouse button; the other actions take a key or a wheel direction
	Binding input;
	if (event.type == SDL_EVENT_MOUSE_BUTTON_DOWN) {
		input = Binding{ BindKind::Mouse, (int)event.button.button };
	}
	else if (event.type == SDL_EVENT_KEY_DOWN && !event.key.repeat) {
		input = Binding{ BindKind::Key, (int)event.key.scancode };
	}
	else if (event.type == SDL_EVENT_MOUSE_WHEEL && event.wheel.y != 0.0f) {
		input = Binding{ BindKind::Wheel, event.wheel.y > 0.0f ? 1 : -1 };
	}
	if (!bindingAllowed(action, input)) {
		return;   // not usable for this action: keep waiting
	}
	if (prefs.get(action) != input) {
		prefs.get(action) = input;
		prefsChanged_ = true;
	}
	captureAction_ = -1;
}
