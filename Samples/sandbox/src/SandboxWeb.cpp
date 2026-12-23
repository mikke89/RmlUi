#include "SandboxWeb.h"

#ifdef RMLUI_PLATFORM_EMSCRIPTEN

	#include <RmlUi/Core/Context.h>
	#include <RmlUi/Core/Input.h>
	#include <SDL3/SDL_keyboard.h>
	#include <cmath>
	#include <cstdlib>
	#include <emscripten.h>
	#include <emscripten/eventloop.h>
	#include <emscripten/html5.h>
	#include <utility>

namespace {
Rml::Context* g_context = nullptr;
Rml::Function<void()> g_run_frame;
Rml::Function<void()> g_save_changes;
Rml::Vector<SandboxWeb::Message> g_messages;

Rml::String g_clipboard_text;
bool g_in_clipboard_shortcut = false;
bool g_clipboard_text_changed = false;

bool g_viewer = false;
bool g_visible = true;
bool g_paused = false;
bool g_in_frame = false;
long g_wake_timeout = 0;
float g_document_height = -1.f;

void ClearWakeTimeout()
{
	if (g_wake_timeout)
		emscripten_clear_timeout(g_wake_timeout);
	g_wake_timeout = 0;
}

void PauseMainLoop()
{
	if (!g_paused)
		emscripten_pause_main_loop();
	g_paused = true;
}

void WakeMainLoop()
{
	ClearWakeTimeout();
	if (g_paused && g_visible)
	{
		g_paused = false;
		emscripten_resume_main_loop();
	}
}

Rml::String TakeString(char* str)
{
	if (!str)
		return {};
	Rml::String result = str;
	std::free(str);
	return result;
}

void SubmitShortcut(Rml::Input::KeyIdentifier key)
{
	g_context->ProcessKeyDown(key, Rml::Input::KM_CTRL);
	g_context->ProcessKeyUp(key, Rml::Input::KM_CTRL);
	WakeMainLoop();
}

void PushMessage(SandboxWeb::Message message)
{
	g_messages.push_back(std::move(message));
	WakeMainLoop();
}
} // namespace

EM_JS_DEPS(sandbox_web, "$UTF8ToString,$stringToNewUTF8");

// Calls into the host object given to the module by 'sandbox.js'. Names are quoted so that they survive minification.
// clang-format off
EM_JS(char*, sandbox_js_canvas_selector, (), { return stringToNewUTF8('#' + Module['canvas']['id']); });
EM_JS(int, sandbox_js_is_viewer, (), { return Module['sandboxHost']?.['viewer'] ? 1 : 0; });
EM_JS(void, sandbox_js_set_document_height, (float height), { Module['sandboxHost']?.['setDocumentHeight']?.(height); });
EM_JS(char*, sandbox_js_storage_get, (const char* key), {
	const host = Module['sandboxHost'];
	const value = host ? host['storageGet'](UTF8ToString(key)) : null;
	return value === null ? 0 : stringToNewUTF8(value);
});
EM_JS(void, sandbox_js_storage_set, (const char* key, const char* value), {
	Module['sandboxHost']?.['storageSet'](UTF8ToString(key), UTF8ToString(value));
});
EM_JS(void, sandbox_js_storage_remove, (const char* key), {
	Module['sandboxHost']?.['storageRemove'](UTF8ToString(key));
});
EM_JS(void, sandbox_js_write_clipboard, (const char* text), {
	Module['sandboxHost']?.['writeClipboard'](UTF8ToString(text));
});
EM_JS(void, sandbox_js_read_clipboard, (), {
	Module['sandboxHost']?.['readClipboard']();
});
EM_JS(void, sandbox_js_open_file, (), {
	Module['sandboxHost']?.['openFile']();
});
EM_JS(void, sandbox_js_share_document,
	(const char* rml, const char* rcss, int override_font_family, const char* active_themes, const char* dp_ratio), {
	Module['sandboxHost']?.['shareDocument']({
		'rml': UTF8ToString(rml),
		'rcss': rcss ? UTF8ToString(rcss) : null,
		'overrideFontFamily': override_font_family !== 0,
		'activeThemes': UTF8ToString(active_themes),
		'dpRatio': UTF8ToString(dp_ratio),
	});
});
EM_JS(void, sandbox_js_share_example, (const char* name), {
	Module['sandboxHost']?.['shareExample'](UTF8ToString(name));
});
EM_JS(void, sandbox_js_open_licenses, (), {
	Module['sandboxHost']?.['openLicenses']();
});
// clang-format on

// Functions called by the page, they must be kept in sync with 'sandbox.js'.
extern "C" {
// Called on input and other activity on the page, which the sandbox may need to respond to.
EMSCRIPTEN_KEEPALIVE void sandbox_web_wake()
{
	WakeMainLoop();
}

// Called after the canvas has been resized, which clears it. Draws it again immediately, waiting for the next frame would
// show the empty canvas in the meantime.
EMSCRIPTEN_KEEPALIVE void sandbox_web_redraw()
{
	if (!g_run_frame || !g_visible || g_in_frame)
		return;

	WakeMainLoop();
	g_run_frame();
}

// Returns non-zero during a frame. When seen from the page, the frame never completed due to an error.
EMSCRIPTEN_KEEPALIVE int sandbox_web_is_in_frame()
{
	return g_in_frame ? 1 : 0;
}

// Called when the page is hidden or closed, in which case there may not be any later frames to save the changes from.
EMSCRIPTEN_KEEPALIVE void sandbox_web_save_changes()
{
	if (g_save_changes)
		g_save_changes();
}

// Called when the sandbox loses keyboard focus, since it is not told about any keys being released after that.
EMSCRIPTEN_KEEPALIVE void sandbox_web_release_keys()
{
	SDL_ResetKeyboard();
	WakeMainLoop();
}

// Called when the mouse wheel is used over the sandbox, with the movement given in wheel steps. Returns non-zero if it was
// consumed. This has to be known immediately for the page to be able to scroll instead, so it bypasses the SDL event queue.
EMSCRIPTEN_KEEPALIVE int sandbox_web_mouse_wheel(float delta_x, float delta_y, int shift, int alt, int meta)
{
	if (!g_context)
		return 0;

	const int key_modifier_state = (shift ? Rml::Input::KM_SHIFT : 0) | (alt ? Rml::Input::KM_ALT : 0) | (meta ? Rml::Input::KM_META : 0);
	const bool propagate = g_context->ProcessMouseWheel(Rml::Vector2f(delta_x, delta_y), key_modifier_state);
	WakeMainLoop();

	return propagate ? 0 : 1;
}

// Called when the sandbox is scrolled into or out of view, there is no need to update it while hidden.
EMSCRIPTEN_KEEPALIVE void sandbox_web_set_visible(int visible)
{
	g_visible = (visible != 0);
	if (g_visible)
	{
		WakeMainLoop();
	}
	else
	{
		ClearWakeTimeout();
		PauseMainLoop();
	}
}

EMSCRIPTEN_KEEPALIVE void sandbox_web_receive_file(const char* file_name, const char* content)
{
	PushMessage({SandboxWeb::Message::Type::OpenedFile, content, file_name, {}});
}

EMSCRIPTEN_KEEPALIVE void sandbox_web_receive_clipboard_text(const char* text)
{
	PushMessage({SandboxWeb::Message::Type::ClipboardText, text, {}, {}});
}

EMSCRIPTEN_KEEPALIVE void sandbox_web_receive_shared_document(const char* rml, const char* rcss, int override_font_family, const char* active_themes,
	const char* dp_ratio)
{
	SandboxWeb::SandboxDocument document;
	document.rml = rml;
	if (rcss)
		document.rcss = rcss;
	document.override_font_family = (override_font_family != 0);
	document.active_themes = active_themes;
	document.dp_ratio = dp_ratio;
	PushMessage({SandboxWeb::Message::Type::SharedDocument, {}, {}, std::move(document)});
}

EMSCRIPTEN_KEEPALIVE void sandbox_web_receive_shared_example(const char* name)
{
	PushMessage({SandboxWeb::Message::Type::SharedExample, name, {}, {}});
}

EMSCRIPTEN_KEEPALIVE void sandbox_web_show_status(const char* message, int error)
{
	PushMessage({error ? SandboxWeb::Message::Type::StatusError : SandboxWeb::Message::Type::Status, message, {}, {}});
}

// Called when the user presses the copy or cut shortcuts. Returns the copied text, or null if nothing was copied.
EMSCRIPTEN_KEEPALIVE const char* sandbox_web_copy(int cut)
{
	if (!g_context)
		return nullptr;

	g_in_clipboard_shortcut = true;
	g_clipboard_text_changed = false;
	SubmitShortcut(cut ? Rml::Input::KI_X : Rml::Input::KI_C);
	g_in_clipboard_shortcut = false;

	return g_clipboard_text_changed ? g_clipboard_text.c_str() : nullptr;
}

// Called with the clipboard text when the user presses the paste shortcut.
EMSCRIPTEN_KEEPALIVE void sandbox_web_paste(const char* text)
{
	if (!g_context)
		return;

	g_clipboard_text = text;
	SubmitShortcut(Rml::Input::KI_V);
}
}

void SandboxWeb::PreInitialize()
{
	g_viewer = sandbox_js_is_viewer();

	// Pages can host several sandboxes, so use the canvas given to this one. Only capture keyboard input while the
	// canvas has focus, so that the rest of the page remains usable.
	const Rml::String canvas_selector = TakeString(sandbox_js_canvas_selector());
	setenv("SDL_EMSCRIPTEN_CANVAS_SELECTOR", canvas_selector.c_str(), 1);
	setenv("SDL_EMSCRIPTEN_KEYBOARD_ELEMENT", canvas_selector.c_str(), 1);
}

void SandboxWeb::Initialize(Rml::Context* context, Rml::Function<void()> run_frame, Rml::Function<void()> save_changes)
{
	g_context = context;
	g_run_frame = std::move(run_frame);
	g_save_changes = std::move(save_changes);
}

void SandboxWeb::Shutdown()
{
	g_context = nullptr;
	g_run_frame = nullptr;
	g_save_changes = nullptr;
	g_messages.clear();
	ClearWakeTimeout();
}

bool SandboxWeb::IsViewer()
{
	return g_viewer;
}

void SandboxWeb::BeginFrame()
{
	g_in_frame = true;
}

void SandboxWeb::EndFrame(double delay)
{
	g_in_frame = false;

	ClearWakeTimeout();
	if (delay <= 0 && g_visible)
		return;

	PauseMainLoop();
	if (g_visible && std::isfinite(delay))
	{
		g_wake_timeout = emscripten_set_timeout(
			[](void*) {
				g_wake_timeout = 0;
				WakeMainLoop();
			},
			delay * 1000.0, nullptr);
	}
}

void SandboxWeb::SetDocumentHeight(float height)
{
	const float css_height = height / GetDevicePixelRatio();
	if (std::abs(css_height - g_document_height) < 0.5f)
		return;

	g_document_height = css_height;
	sandbox_js_set_document_height(css_height);
}

float SandboxWeb::GetDevicePixelRatio()
{
	return float(emscripten_get_device_pixel_ratio());
}

void SandboxWeb::SetClipboardText(const Rml::String& text)
{
	g_clipboard_text = text;
	g_clipboard_text_changed = true;

	// During clipboard shortcuts the page itself places the text on the clipboard.
	if (!g_in_clipboard_shortcut)
		sandbox_js_write_clipboard(text.c_str());
}

void SandboxWeb::GetClipboardText(Rml::String& text)
{
	text = g_clipboard_text;
}

Rml::String SandboxWeb::LoadStorageItem(const Rml::String& key)
{
	return TakeString(sandbox_js_storage_get(key.c_str()));
}

void SandboxWeb::SaveStorageItem(const Rml::String& key, const Rml::String& value)
{
	sandbox_js_storage_set(key.c_str(), value.c_str());
}

void SandboxWeb::RemoveStorageItem(const Rml::String& key)
{
	sandbox_js_storage_remove(key.c_str());
}

void SandboxWeb::RequestOpenFile()
{
	sandbox_js_open_file();
}

void SandboxWeb::RequestClipboardText()
{
	sandbox_js_read_clipboard();
}

void SandboxWeb::ShareDocument(const SandboxDocument& document)
{
	sandbox_js_share_document(document.rml.c_str(), document.rcss ? document.rcss->c_str() : nullptr, document.override_font_family ? 1 : 0,
		document.active_themes.c_str(), document.dp_ratio.c_str());
}

void SandboxWeb::ShareExample(const Rml::String& name)
{
	sandbox_js_share_example(name.c_str());
}

void SandboxWeb::OpenLicenses()
{
	sandbox_js_open_licenses();
}

Rml::Vector<SandboxWeb::Message> SandboxWeb::PopMessages()
{
	return std::exchange(g_messages, {});
}

#else

void SandboxWeb::PreInitialize() {}
void SandboxWeb::Initialize(Rml::Context* /*context*/, Rml::Function<void()> /*run_frame*/, Rml::Function<void()> /*save_changes*/) {}
void SandboxWeb::Shutdown() {}
bool SandboxWeb::IsViewer()
{
	return false;
}
void SandboxWeb::BeginFrame() {}
void SandboxWeb::EndFrame(double /*delay*/) {}
void SandboxWeb::SetDocumentHeight(float /*height*/) {}
float SandboxWeb::GetDevicePixelRatio()
{
	return 1.f;
}
void SandboxWeb::SetClipboardText(const Rml::String& /*text*/) {}
void SandboxWeb::GetClipboardText(Rml::String& /*text*/) {}
Rml::String SandboxWeb::LoadStorageItem(const Rml::String& /*key*/)
{
	return {};
}
void SandboxWeb::SaveStorageItem(const Rml::String& /*key*/, const Rml::String& /*value*/) {}
void SandboxWeb::RemoveStorageItem(const Rml::String& /*key*/) {}
void SandboxWeb::RequestOpenFile() {}
void SandboxWeb::RequestClipboardText() {}
void SandboxWeb::ShareDocument(const SandboxDocument& /*document*/) {}
void SandboxWeb::ShareExample(const Rml::String& /*name*/) {}
void SandboxWeb::OpenLicenses() {}
Rml::Vector<SandboxWeb::Message> SandboxWeb::PopMessages()
{
	return {};
}

#endif
