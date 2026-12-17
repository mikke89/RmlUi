#include "DemoWindow.h"
#include "RmlUi/Core/StreamMemory.h"
#include <RmlUi/Core/Context.h>
#include <RmlUi/Core/ElementDocument.h>
#include <RmlUi/Core/Elements/ElementFormControl.h>
#include <RmlUi/Core/FileInterface.h>
#include <RmlUi/Core/StyleSheetContainer.h>
#include <RmlUi_Backend.h>

bool DemoWindow::Initialize(const Rml::String& title, Rml::Context* context)
{
	using namespace Rml;

	document = context->LoadDocument("basic/demo/data/demo.rml");
	if (!document)
		return false;

	document->GetElementById("title")->SetInnerRML(title);

	gauge = document->GetElementById("gauge");
	progress_horizontal = document->GetElementById("progress_horizontal");

	document->Show();

	return true;
}

void DemoWindow::Shutdown()
{
	if (document)
	{
		document->Close();
		document = nullptr;
	}
}

void DemoWindow::Update()
{
	if (submitting && gauge && progress_horizontal)
	{
		using namespace Rml;
		constexpr float progressbars_time = 2.f;
		const float progress = Math::Min(float(GetSystemInterface()->GetElapsedTime() - submitting_start_time) / progressbars_time, 2.f);

		float value_gauge = 1.0f;
		float value_horizontal = 0.0f;
		if (progress < 1.0f)
			value_gauge = 0.5f - 0.5f * Math::Cos(Math::RMLUI_PI * progress);
		else
			value_horizontal = 0.5f - 0.5f * Math::Cos(Math::RMLUI_PI * (progress - 1.0f));

		progress_horizontal->SetAttribute("value", value_horizontal);

		const float value_begin = 0.09f;
		const float value_end = 1.f - value_begin;
		float value_mapped = value_begin + value_gauge * (value_end - value_begin);
		gauge->SetAttribute("value", value_mapped);

		auto value_gauge_str = CreateString("%d %%", Math::RoundToInteger(value_gauge * 100.f));
		auto value_horizontal_str = CreateString("%d %%", Math::RoundToInteger(value_horizontal * 100.f));

		if (auto el_value = document->GetElementById("gauge_value"))
			el_value->SetInnerRML(value_gauge_str);
		if (auto el_value = document->GetElementById("progress_value"))
			el_value->SetInnerRML(value_horizontal_str);

		String label = "Placing tubes";
		size_t num_dots = (size_t(progress * 10.f) % 4);
		if (progress > 1.0f)
			label += "... Placed! Assembling message";
		if (progress < 2.0f)
			label += String(num_dots, '.');
		else
			label += "... Done!";

		if (auto el_label = document->GetElementById("progress_label"))
			el_label->SetInnerRML(label);

		if (progress >= 2.0f)
		{
			submitting = false;
			if (auto el_output = document->GetElementById("form_output"))
				el_output->SetInnerRML(submit_message);
		}

		document->GetContext()->RequestNextUpdate(.0);
	}
}

void DemoWindow::ProcessEvent(Rml::Event& event)
{
	using namespace Rml;

	switch (event.GetId())
	{
	case EventId::Keydown:
	{
		Rml::Input::KeyIdentifier key_identifier = (Rml::Input::KeyIdentifier)event.GetParameter<int>("key_identifier", 0);

		if (key_identifier == Rml::Input::KI_ESCAPE)
			Backend::RequestExit();
	}
	break;

	default: break;
	}
}

Rml::ElementDocument* DemoWindow::GetDocument()
{
	return document;
}

void DemoWindow::SubmitForm(Rml::String in_submit_message)
{
	submitting = true;
	submitting_start_time = Rml::GetSystemInterface()->GetElapsedTime();
	submit_message = in_submit_message;
	if (auto el_output = document->GetElementById("form_output"))
		el_output->SetInnerRML("");
	if (auto el_progress = document->GetElementById("submit_progress"))
		el_progress->SetProperty("display", "block");
}

TweeningParameters DemoWindow::GetTweeningParameters() const
{
	return tweening_parameters;
}

void DemoWindow::SetTweeningParameters(TweeningParameters in_tweening_parameters)
{
	tweening_parameters = in_tweening_parameters;
}
