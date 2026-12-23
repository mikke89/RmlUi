#pragma once

#include "SandboxStorage.h"
#include "SandboxSystemInterface.h"
#include "SandboxWeb.h"
#include <RmlUi/Core/Element.h>
#include <RmlUi/Core/Elements/ElementFormControl.h>
#include <RmlUi/Core/EventListener.h>
#include <optional>

class XMLNodeHandlerSandboxMeta;

class SandboxWindow : public Rml::EventListener {
public:
	SandboxWindow(SandboxSystemInterface* logger, SandboxFileInterface* file_interface);

	bool Initialize(Rml::Context* context);
	void Shutdown();

	void Update();
	void PostUpdate();

	void SavePendingChanges();
	double GetNextSaveDelay() const;

	void ProcessEvent(Rml::Event& event) override;

private:
	void ReloadSandboxDocument();
	void UpdateSandboxStylesheet();
	void SetRmlSource(const Rml::String& rml_source);

	void LoadDocumentFromFile();
	void LoadDocumentFromClipboard();
	void LoadDocumentFromSource(const Rml::String& rml_source, const std::optional<Rml::String>& rcss_source, bool inject_rcss,
		const Rml::String& status);
	void LoadStyleSheetFromSource(const Rml::String& rcss_source, const Rml::String& status);
	void LoadLinkedDocument(const SandboxWeb::SandboxDocument& source, const Rml::String& status);

	void ListExamples();
	void LoadExample(Rml::Element* example);
	void LoadAdjacentExample(int offset);
	void SetCurrentExample(Rml::Element* example);
	Rml::Element* FindExample(const Rml::String& name);
	std::optional<SandboxWeb::SandboxDocument> ReadExample(Rml::Element* example) const;

	SandboxWeb::SandboxDocument GetCurrentDocument() const;
	void CopyLink();
	void ProcessWebMessages();
	void RefreshMessages();

	void SetStatus(const Rml::String& message, bool error);

	Rml::ElementList GetFormControls();

	void ApplyWorkingDirectory();
	void ApplyActiveThemes();
	void ApplyUiScale();
	void ApplyDpRatio();
	float GetUiScale() const;
	float GetTargetDpRatio() const;
	void ApplyRcssSourceVisibility();
	void ClearMessages();
	void ResetAllSettings();
	void InitializeOrAbort(Rml::Context* context);

	void DirtyStorage();
	bool LoadFromStorage();
	void SaveToStorage();

	SandboxSystemInterface* system_interface;
	SandboxFileInterface* file_interface;
	float initial_dp_ratio = 0.f;
	float applied_ui_scale = 0.f;

	Rml::ElementDocument* document = nullptr;
	Rml::ElementDocument* sandbox_document = nullptr;

	Rml::SharedPtr<Rml::StyleSheetContainer> base_style_sheet;
	Rml::SharedPtr<Rml::StyleSheetContainer> fragment_style_sheet;
	Rml::SharedPtr<Rml::StyleSheetContainer> sandbox_style_sheet;

	Rml::String sandbox_source_url;

	Rml::ElementFormControl* el_rml_source = nullptr;
	Rml::ElementFormControl* el_rcss_source = nullptr;
	Rml::ElementFormControl* el_file_path = nullptr;
	Rml::ElementFormControl* el_working_directory = nullptr;
	Rml::ElementFormControl* el_themes = nullptr;
	Rml::ElementFormControl* el_dp_ratio = nullptr;
	Rml::ElementFormControl* el_inject_rcss = nullptr;
	Rml::ElementFormControl* el_override_font_family = nullptr;
	Rml::Element* el_target = nullptr;
	Rml::Element* el_menu = nullptr;
	Rml::Element* el_sources = nullptr;
	Rml::Element* el_status = nullptr;
	Rml::Element* el_messages = nullptr;
	Rml::Element* el_dropdown_menu = nullptr;
	Rml::Element* el_dropdown_menu_button = nullptr;
	Rml::Element* el_browse_examples = nullptr;
	Rml::Element* el_example_title = nullptr;
	Rml::Element* el_examples = nullptr;

	Rml::Element* current_example = nullptr;

	bool storage_dirty = false;
	bool disable_power_saving = false;
	double next_storage_save_time = 0;

	Rml::SharedPtr<XMLNodeHandlerSandboxMeta> meta_handler;
};
