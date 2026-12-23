#pragma once

#include <RmlUi/Core/Platform.h>
#include <RmlUi/Core/Types.h>
#include <optional>

namespace Rml {
class Context;
}

/**
    Bridge between the sandbox and its hosting web page, see 'web/sandbox.js' for the page side. The functions do nothing
    when not compiled for the browser.
 */
namespace SandboxWeb {

#ifdef RMLUI_PLATFORM_EMSCRIPTEN
constexpr bool is_browser = true;
#else
constexpr bool is_browser = false;
#endif

struct SandboxDocument {
	Rml::String rml;
	std::optional<Rml::String> injected_rcss;
	bool override_font_family = true;
	Rml::String active_themes;
	Rml::String dp_ratio;
};
inline bool operator==(const SandboxDocument& a, const SandboxDocument& b)
{
	return a.rml == b.rml && a.injected_rcss == b.injected_rcss && a.override_font_family == b.override_font_family &&
		a.active_themes == b.active_themes && a.dp_ratio == b.dp_ratio;
}

void ConfigureBackend();
void Initialize(Rml::Context* context, Rml::Function<void()> run_frame, Rml::Function<void()> save_changes);
void Shutdown();

bool IsPreviewMode();

void BeginFrame();
void EndFrame(double next_update_delay);

void ReportDocumentHeight(float height);

float GetDevicePixelRatio();

void SetClipboardText(const Rml::String& text);
void GetClipboardText(Rml::String& text);

Rml::String LoadStorageItem(const Rml::String& key);
void SaveStorageItem(const Rml::String& key, const Rml::String& value);
void RemoveStorageItem(const Rml::String& key);

void RequestOpenFile();
void RequestClipboardText();
void CopyDocumentLink(const SandboxDocument& document);
void CopyExampleLink(const Rml::String& example_name);
void OpenLicenses();

struct Message {
	enum class Type { OpenedFile, ClipboardText, LinkedDocument, LinkedExample, Status, StatusError };
	Type type;
	Rml::String text;
	Rml::String file_name;
	SandboxDocument document;
};
Rml::Vector<Message> PopMessages();

} // namespace SandboxWeb
