#include "XMLNodeHandlerTextArea.h"
#include "../../../Include/RmlUi/Core/Core.h"
#include "../../../Include/RmlUi/Core/Elements/ElementFormControlTextArea.h"
#include "../../../Include/RmlUi/Core/Factory.h"
#include "../../../Include/RmlUi/Core/SystemInterface.h"
#include "../../../Include/RmlUi/Core/XMLParser.h"

namespace Rml {

XMLNodeHandlerTextArea::XMLNodeHandlerTextArea() {}

XMLNodeHandlerTextArea::~XMLNodeHandlerTextArea() {}

Element* XMLNodeHandlerTextArea::ElementStart(XMLParser* parser, const String& name, const XMLAttributes& attributes)
{
	Element* parent = parser->GetParseFrame()->element;
	if (!parent)
		return nullptr;

	ElementFormControlTextArea* text_area = rmlui_dynamic_cast<ElementFormControlTextArea*>(parent);
	if (text_area)
		return nullptr;

	ElementPtr new_element = Factory::InstanceElement(parent, name, name, attributes);
	if (!new_element)
		return nullptr;

	Element* result = parent->AppendChild(std::move(new_element));

	return result;
}

bool XMLNodeHandlerTextArea::ElementEnd(XMLParser* /*parser*/, const String& /*name*/)
{
	return true;
}

bool XMLNodeHandlerTextArea::ElementData(XMLParser* parser, const String& data, XMLDataType /*type*/)
{
	ElementFormControlTextArea* text_area = rmlui_dynamic_cast<ElementFormControlTextArea*>(parser->GetParseFrame()->element);
	if (!text_area)
		return false;

	// Do any necessary translation.
	String translated_data;
	GetSystemInterface()->TranslateString(translated_data, StringUtilities::DecodeRml(data));

	text_area->SetValue(translated_data);

	return true;
}

} // namespace Rml
