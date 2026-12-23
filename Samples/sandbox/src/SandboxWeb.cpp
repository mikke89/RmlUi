#include "SandboxWeb.h"

#ifndef RMLUI_PLATFORM_EMSCRIPTEN

void SandboxWeb::ConfigureBackend() {}
void SandboxWeb::Initialize(Rml::Context* /*context*/, Rml::Function<void()> /*run_frame*/, Rml::Function<void()> /*save_changes*/) {}
void SandboxWeb::Shutdown() {}
bool SandboxWeb::IsPreviewMode()
{
	return false;
}
void SandboxWeb::BeginFrame() {}
void SandboxWeb::EndFrame(double /*next_update_delay*/) {}
void SandboxWeb::ReportDocumentHeight(float /*height*/) {}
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
void SandboxWeb::CopyDocumentLink(const SandboxDocument& /*document*/) {}
void SandboxWeb::CopyExampleLink(const Rml::String& /*example_name*/) {}
void SandboxWeb::OpenLicenses() {}
Rml::Vector<SandboxWeb::Message> SandboxWeb::PopMessages()
{
	return {};
}

#else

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
bool g_defer_clipboard_write_to_page = false;
bool g_clipboard_text_changed = false;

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

// Property names are quoted so that they survive minification.
// clang-format off
EM_JS(char*, sandbox_js_canvas_selector, (), { return stringToNewUTF8('#' + Module['canvas']['id']); });
EM_JS(int, sandbox_js_is_preview_mode, (), { return Module['sandboxHost']?.['previewMode'] ? 1 : 0; });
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
EM_JS(void, sandbox_js_copy_document_link,
	(const char* rml, const char* rcss, int override_font_family, const char* active_themes, const char* dp_ratio), {
	Module['sandboxHost']?.['copyDocumentLink']({
		'rml': UTF8ToString(rml),
		'rcss': rcss ? UTF8ToString(rcss) : null,
		'overrideFontFamily': override_font_family !== 0,
		'activeThemes': UTF8ToString(active_themes),
		'dpRatio': UTF8ToString(dp_ratio),
	});
});
EM_JS(void, sandbox_js_copy_example_link, (const char* name), {
	Module['sandboxHost']?.['copyExampleLink'](UTF8ToString(name));
});
EM_JS(void, sandbox_js_open_licenses, (), {
	Module['sandboxHost']?.['openLicenses']();
});
// clang-format on

extern "C" {
EMSCRIPTEN_KEEPALIVE void sandbox_web_wake()
{
	WakeMainLoop();
}

EMSCRIPTEN_KEEPALIVE void sandbox_web_redraw()
{
	if (!g_run_frame || !g_visible || g_in_frame)
		return;

	WakeMainLoop();
	g_run_frame();
}

EMSCRIPTEN_KEEPALIVE int sandbox_web_is_in_frame()
{
	return g_in_frame ? 1 : 0;
}

EMSCRIPTEN_KEEPALIVE void sandbox_web_save_changes()
{
	if (g_save_changes)
		g_save_changes();
}

EMSCRIPTEN_KEEPALIVE void sandbox_web_release_keys()
{
	SDL_ResetKeyboard();
	WakeMainLoop();
}

EMSCRIPTEN_KEEPALIVE int sandbox_web_mouse_wheel(float steps_x, float steps_y, int shift, int alt, int meta)
{
	if (!g_context)
		return 0;

	const int key_modifier_state = (shift ? Rml::Input::KM_SHIFT : 0) | (alt ? Rml::Input::KM_ALT : 0) | (meta ? Rml::Input::KM_META : 0);
	const bool propagate = g_context->ProcessMouseWheel(Rml::Vector2f(steps_x, steps_y), key_modifier_state);
	WakeMainLoop();

	return propagate ? 0 : 1;
}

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

EMSCRIPTEN_KEEPALIVE void sandbox_web_receive_linked_document(const char* rml, const char* rcss, int override_font_family, const char* active_themes,
	const char* dp_ratio)
{
	SandboxWeb::SandboxDocument document;
	document.rml = rml;
	if (rcss)
		document.injected_rcss = rcss;
	document.override_font_family = (override_font_family != 0);
	document.active_themes = active_themes;
	document.dp_ratio = dp_ratio;
	PushMessage({SandboxWeb::Message::Type::LinkedDocument, {}, {}, std::move(document)});
}

EMSCRIPTEN_KEEPALIVE void sandbox_web_receive_linked_example(const char* name)
{
	PushMessage({SandboxWeb::Message::Type::LinkedExample, name, {}, {}});
}

EMSCRIPTEN_KEEPALIVE void sandbox_web_show_status(const char* message, int error)
{
	PushMessage({error ? SandboxWeb::Message::Type::StatusError : SandboxWeb::Message::Type::Status, message, {}, {}});
}

EMSCRIPTEN_KEEPALIVE const char* sandbox_web_copy(int cut)
{
	if (!g_context)
		return nullptr;

	g_defer_clipboard_write_to_page = true;
	g_clipboard_text_changed = false;
	SubmitShortcut(cut ? Rml::Input::KI_X : Rml::Input::KI_C);
	g_defer_clipboard_write_to_page = false;

	return g_clipboard_text_changed ? g_clipboard_text.c_str() : nullptr;
}

EMSCRIPTEN_KEEPALIVE void sandbox_web_paste(const char* text)
{
	if (!g_context)
		return;

	g_clipboard_text = text;
	SubmitShortcut(Rml::Input::KI_V);
}
}

void SandboxWeb::ConfigureBackend()
{
	const Rml::String canvas_selector = TakeString(sandbox_js_canvas_selector());
	setenv("SDL_EMSCRIPTEN_CANVAS_SELECTOR", canvas_selector.c_str(), 1);
	// SDL otherwise captures the keyboard input of the whole page.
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

bool SandboxWeb::IsPreviewMode()
{
	return sandbox_js_is_preview_mode() != 0;
}

void SandboxWeb::BeginFrame()
{
	g_in_frame = true;
}

void SandboxWeb::EndFrame(double next_update_delay)
{
	g_in_frame = false;

	ClearWakeTimeout();
	if (next_update_delay <= 0 && g_visible)
		return;

	PauseMainLoop();
	if (g_visible && std::isfinite(next_update_delay))
	{
		g_wake_timeout = emscripten_set_timeout(
			[](void*) {
				g_wake_timeout = 0;
				WakeMainLoop();
			},
			next_update_delay * 1000.0, nullptr);
	}
}

void SandboxWeb::ReportDocumentHeight(float height)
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

	if (!g_defer_clipboard_write_to_page)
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

void SandboxWeb::CopyDocumentLink(const SandboxDocument& document)
{
	sandbox_js_copy_document_link(document.rml.c_str(), document.injected_rcss ? document.injected_rcss->c_str() : nullptr,
		document.override_font_family ? 1 : 0, document.active_themes.c_str(), document.dp_ratio.c_str());
}

void SandboxWeb::CopyExampleLink(const Rml::String& example_name)
{
	sandbox_js_copy_example_link(example_name.c_str());
}

void SandboxWeb::OpenLicenses()
{
	sandbox_js_open_licenses();
}

Rml::Vector<SandboxWeb::Message> SandboxWeb::PopMessages()
{
	return std::exchange(g_messages, {});
}

#endif
