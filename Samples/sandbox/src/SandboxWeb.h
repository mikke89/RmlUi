#pragma once

#include <RmlUi/Core/Platform.h>
#include <RmlUi/Core/Types.h>
#include <optional>

namespace Rml {
class Context;
}

/**
    Bridge between the sandbox and its hosting web page, when compiled for the browser. The page side is implemented in
    'web/sandbox.js'. Requests to the page are completed asynchronously, with their results returned through
    PopMessages(). When not compiled for the browser, the functions do nothing.
 */
namespace SandboxWeb {

#ifdef RMLUI_PLATFORM_EMSCRIPTEN
constexpr bool is_browser = true;
#else
constexpr bool is_browser = false;
#endif

// The sources of a document, together with the settings that affect how it is displayed.
struct SandboxDocument {
	Rml::String rml;
	// Only set when the style sheet is injected into the document.
	std::optional<Rml::String> rcss;
	bool override_font_family = true;
	Rml::String active_themes;
	Rml::String dp_ratio;
};
inline bool operator==(const SandboxDocument& a, const SandboxDocument& b)
{
	return a.rml == b.rml && a.rcss == b.rcss && a.override_font_family == b.override_font_family && a.active_themes == b.active_themes &&
		a.dp_ratio == b.dp_ratio;
}

// Must be called before the backend is initialized.
void PreInitialize();
// Routes clipboard shortcuts and the mouse wheel from the page to the given context. The functions are called when the page
// needs an updated frame immediately, and when it is about to be closed, respectively.
void Initialize(Rml::Context* context, Rml::Function<void()> run_frame, Rml::Function<void()> save_changes);
void Shutdown();

// In viewer mode, the page only shows the sandboxed document, without the sandbox interface.
bool IsViewer();

// Call at the beginning and end of each frame. The main loop is then paused until the given delay has passed, or until the
// page reports input or other activity. Pages can host several sandboxes, which should not keep rendering while idle.
void BeginFrame();
void EndFrame(double delay);

// Reports the height of the sandboxed document in pixels, so that the page can fit a viewer to its content.
void SetDocumentHeight(float height);

float GetDevicePixelRatio();

void SetClipboardText(const Rml::String& text);
void GetClipboardText(Rml::String& text);

Rml::String LoadStorageItem(const Rml::String& key);
void SaveStorageItem(const Rml::String& key, const Rml::String& value);
void RemoveStorageItem(const Rml::String& key);

void RequestOpenFile();
void RequestClipboardText();
// Copies a link to the clipboard, which contains the given document, or refers to the given example.
void ShareDocument(const SandboxDocument& document);
void ShareExample(const Rml::String& name);
// Opens the page with the licenses of everything included in the web version.
void OpenLicenses();

struct Message {
	enum class Type { OpenedFile, ClipboardText, SharedDocument, SharedExample, Status, StatusError };
	Type type;
	// The opened file contents, clipboard text, example name, or status message.
	Rml::String text;
	Rml::String file_name;
	SandboxDocument document;
};
Rml::Vector<Message> PopMessages();

} // namespace SandboxWeb
