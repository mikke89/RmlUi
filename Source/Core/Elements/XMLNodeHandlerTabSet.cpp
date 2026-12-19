#include "XMLNodeHandlerTabSet.h"
#include "../../../Include/RmlUi/Core/Elements/ElementTabSet.h"
#include "../../../Include/RmlUi/Core/Factory.h"
#include "../../../Include/RmlUi/Core/Log.h"
#include "../../../Include/RmlUi/Core/XMLParser.h"

namespace Rml {

XMLNodeHandlerTabSet::XMLNodeHandlerTabSet() {}

XMLNodeHandlerTabSet::~XMLNodeHandlerTabSet() {}

Element* XMLNodeHandlerTabSet::ElementStart(XMLParser* parser, const String& name, const XMLAttributes& attributes)
{
	RMLUI_ASSERT(name == "tabset" || name == "tabs" || name == "tab" || name == "panels" || name == "panel");

	Element* parent = parser->GetParseFrame()->element;
	if (!parent)
		return nullptr;

	if (name == "tabset")
	{
		// Call this node handler for all children
		parser->PushHandler("tabset");

		// Attempt to instance the tabset
		ElementPtr element = Factory::InstanceElement(parent, name, name, attributes);
		ElementTabSet* tabset = rmlui_dynamic_cast<ElementTabSet*>(element.get());
		if (!tabset)
		{
			Log::Message(Log::LT_ERROR, "Instancer failed to create element for tag %s.", name.c_str());
			return nullptr;
		}

		// Add the TabSet into the document
		Element* result = parent->AppendChild(std::move(element));

		return result;
	}
	else if (name == "tab")
	{
		// Call default element handler for all children.
		parser->PushDefaultHandler();

		ElementPtr tab_element = Factory::InstanceElement(parent, "*", "tab", attributes);
		Element* result = nullptr;

		ElementTabSet* tabset = rmlui_dynamic_cast<ElementTabSet*>(parent);
		if (tabset)
		{
			result = tab_element.get();
			tabset->SetTab(-1, std::move(tab_element));
		}

		return result;
	}
	else if (name == "panel")
	{
		// Call default element handler for all children.
		parser->PushDefaultHandler();

		ElementPtr panel_element = Factory::InstanceElement(parent, "*", "panel", attributes);
		Element* result = nullptr;

		ElementTabSet* tabset = rmlui_dynamic_cast<ElementTabSet*>(parent);
		if (tabset)
		{
			result = panel_element.get();
			tabset->SetPanel(-1, std::move(panel_element));
		}

		return result;
	}
	else if (name == "tabs" || name == "panels")
	{
		// Use the element handler to add the tabs and panels elements to the the tabset (this allows users to
		// style them nicely), but don't return the new element, as we still want the tabset to be the top of the
		// parser's node stack.

		ElementPtr element = Factory::InstanceElement(parent, name, name, attributes);
		if (!element)
		{
			Log::Message(Log::LT_ERROR, "Instancer failed to create element for tag %s.", name.c_str());
			return nullptr;
		}

		parent->AppendChild(std::move(element));

		return nullptr;
	}

	return nullptr;
}

bool XMLNodeHandlerTabSet::ElementEnd(XMLParser* /*parser*/, const String& /*name*/)
{
	return true;
}

bool XMLNodeHandlerTabSet::ElementData(XMLParser* parser, const String& data, XMLDataType /*type*/)
{
	Element* parent = parser->GetParseFrame()->element;
	if (!parent)
		return false;
	return Factory::InstanceElementText(parent, data);
}

} // namespace Rml
