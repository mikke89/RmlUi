#include "SandboxStorage.h"
#include "SandboxSystemInterface.h"
#include "SandboxWeb.h"
#include "SandboxWindow.h"
#include <RmlUi/Core/Core.h>
#include <RmlUi/Core/ElementDocument.h>
#include <RmlUi/Debugger.h>
#include <PlatformExtensions.h>
#include <RmlUi_Backend.h>
#include <Shell.h>

#ifdef RMLUI_PLATFORM_EMSCRIPTEN
	#include <emscripten.h>
#endif

struct LoopData {
	bool& running;
	SandboxWindow& sandbox_window;
	Rml::Context*& context;
};

void main_loop(void* loop_data)
{
	auto&& [running, sandbox_window, context] = *static_cast<LoopData*>(loop_data);

	SandboxWeb::BeginFrame();

	running = Backend::ProcessEvents(context, &Shell::ProcessKeyDownShortcuts, true);

	sandbox_window.Update();
	context->Update();
	sandbox_window.PostUpdate();

	Backend::BeginFrame();
	context->Render();
	Backend::PresentFrame();

#ifdef RMLUI_PLATFORM_EMSCRIPTEN
	if (!running)
		emscripten_cancel_main_loop();
	else
		SandboxWeb::EndFrame(Rml::Math::Min(context->GetNextUpdateDelay(), sandbox_window.GetNextSaveDelay()));
#endif
}

#if defined RMLUI_PLATFORM_WIN32
	#include <RmlUi_Include_Windows.h>
int APIENTRY WinMain(HINSTANCE /*instance_handle*/, HINSTANCE /*previous_instance_handle*/, char* /*command_line*/, int /*command_show*/)
#else
int main(int /*argc*/, char** /*argv*/)
#endif
{
	const int width = 1600;
	const int height = 890;

	const Rml::String samples_root = PlatformExtensions::FindSamplesRoot();
	if (samples_root.empty())
		return -1;

	SandboxWeb::ConfigureBackend();

	// Constructs the system and render interfaces, creates a window, and attaches the renderer.
	if (!Backend::Initialize("RmlUi Sandbox", width, height, true))
		return -1;

	// Install the custom interfaces before initializing RmlUi.
	SandboxFileInterface sandbox_file_interface{samples_root};
	SandboxSystemInterface sandbox_system_interface{Backend::GetSystemInterface()};
	Rml::SetFileInterface(&sandbox_file_interface);
	Rml::SetSystemInterface(&sandbox_system_interface);
	Rml::SetRenderInterface(Backend::GetRenderInterface());

	// RmlUi initialisation.
	Rml::Initialise();

	// Create the main RmlUi context.
	Rml::Context* context = Rml::CreateContext("main", Rml::Vector2i(width, height));
	if (!context)
	{
		Rml::Shutdown();
		Backend::Shutdown();
		return -1;
	}

	Rml::Debugger::Initialise(context);
	context->GetDocument("rmlui-debug-log-beacon")->SetProperty("visibility", "hidden");

	Shell::LoadFonts();

	// Run this once to ensure the backend initializes the dp-ratio before constructing the sandbox window. The sandbox
	// window uses this initial dp-ratio as a reference.
	Backend::ProcessEvents(context, &Shell::ProcessKeyDownShortcuts, true);

	SandboxWindow sandbox_window{&sandbox_system_interface, &sandbox_file_interface};
	if (!sandbox_window.Initialize(context))
	{
		Rml::Shutdown();
		Backend::Shutdown();
		return -1;
	}

	bool running = true;
	LoopData loop_data{running, sandbox_window, context};

	SandboxWeb::Initialize(context, [&] { main_loop(&loop_data); }, [&] { sandbox_window.SavePendingChanges(); });

#ifdef RMLUI_PLATFORM_EMSCRIPTEN
	// We implement the recommended callback-style for emscripten in this sample only. It is a bit more invasive code-wise, but allows us to
	// disable asyncify, which reduces the binary size and should improve performance.
	emscripten_set_main_loop_arg(main_loop, &loop_data, 0, true);
#else
	while (running)
	{
		main_loop(&loop_data);
	}

#endif

	sandbox_window.Shutdown();
	SandboxWeb::Shutdown();
	Rml::Shutdown();
	Backend::Shutdown();

	return 0;
}
