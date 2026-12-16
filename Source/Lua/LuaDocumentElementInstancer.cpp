#include "LuaDocumentElementInstancer.h"
#include "LuaDocument.h"

namespace Rml {
namespace Lua {

/// Instances an element given the tag name and attributes.
/// @param[in] parent The element the new element is destined to be parented to.
/// @param[in] tag The tag of the element to instance.
/// @param[in] attributes Dictionary of attributes.
ElementPtr LuaDocumentElementInstancer::InstanceElement(Element* /*parent*/, const String& tag, const XMLAttributes& /*attributes*/)
{
	++active_documents;
	return ElementPtr(new LuaDocument(tag));
}
/// Releases an element instanced by this instancer.
/// @param[in] element The element to release.
void LuaDocumentElementInstancer::ReleaseElement(Element* element)
{
	RMLUI_ASSERT(active_documents > 0);
	--active_documents;
	delete element;
}

} // namespace Lua
} // namespace Rml
