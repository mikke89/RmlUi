#pragma once

#include <RmlUi/Core/ElementInstancer.h>

namespace Rml {
namespace Lua {

class LuaDocumentElementInstancer : public ::Rml::ElementInstancer {
public:
	/// Instances an element given the tag name and attributes.
	/// @param[in] parent The element the new element is destined to be parented to.
	/// @param[in] tag The tag of the element to instance.
	/// @param[in] attributes Dictionary of attributes.
	ElementPtr InstanceElement(Element* parent, const String& tag, const XMLAttributes& attributes) override;
	/// Releases an element instanced by this instancer.
	/// @param[in] element The element to release.
	void ReleaseElement(Element* element) override;

	size_t GetNumActiveDocuments() const { return active_documents; }

private:
	size_t active_documents = 0;
};

} // namespace Lua
} // namespace Rml
