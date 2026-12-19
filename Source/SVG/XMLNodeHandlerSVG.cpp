#include "XMLNodeHandlerSVG.h"

namespace Rml {
namespace SVG {
	bool XMLNodeHandlerSVG::ElementData(XMLParser* parser, const String& data, XMLDataType /*type*/)
	{
		Element* parent = parser->GetParseFrame()->element;
		if (!parent)
			return false;

		auto* element = rmlui_dynamic_cast<ElementSVG*>(parent);
		RMLUI_ASSERT(element);
		if (element)
			element->SetInnerRML(data);

		return true;
	}
} // namespace SVG
} // namespace Rml
