#include "LuaPlugin.h"
#include "LuaDocumentElementInstancer.h"
#include "LuaEventListenerInstancer.h"
#include "RmlUi.h"
#include <RmlUi/Core/Factory.h>
#include <RmlUi/Core/FileInterface.h>
#include <RmlUi/Core/Log.h>
#include <RmlUi/Core/StringUtilities.h>
#include <RmlUi/Lua/Lua.h>
#include <RmlUi/Lua/LuaType.h>
#include <RmlUi/Lua/Utilities.h>
// the types I made
#include "Colourb.h"
#include "Colourf.h"
#include "Context.h"
#include "ContextDocumentsProxy.h"
#include "Document.h"
#include "Element.h"
#include "ElementAttributesProxy.h"
#include "ElementChildNodesProxy.h"
#include "ElementInstancer.h"
#include "ElementStyleProxy.h"
#include "ElementText.h"
#include "Event.h"
#include "EventParametersProxy.h"
#include "GlobalLuaFunctions.h"
#include "Log.h"
#include "RmlUiContextsProxy.h"
#include "Vector2f.h"
#include "Vector2i.h"
// Control types
#include "Elements/ElementForm.h"
#include "Elements/ElementFormControl.h"
#include "Elements/ElementFormControlInput.h"
#include "Elements/ElementFormControlSelect.h"
#include "Elements/ElementFormControlTextArea.h"
#include "Elements/ElementTabSet.h"
#include "Elements/SelectOptionsProxy.h"

namespace Rml {
namespace Lua {

static LuaPlugin* g_instance = nullptr;
static lua_State* g_L = nullptr;

/** This will populate the global Lua table with all of the Lua core types by calling LuaType<T>::Register
@remark This is called automatically by LuaPlugin::OnInitialise(). */
static void RegisterTypes(const Options& options);

LuaPlugin::LuaPlugin(lua_State* lua_state, const Options& options) : options(options)
{
	RMLUI_ASSERT(g_instance == nullptr);
	RMLUI_ASSERT(g_L == nullptr);
	g_instance = this;
	g_L = lua_state;
}

int LuaPlugin::GetEventClasses()
{
	return EVT_BASIC;
}

void LuaPlugin::OnInitialise()
{
	if (g_L == nullptr)
	{
		Log::Message(Log::LT_INFO, "Loading Lua plugin using a new Lua state.");
		g_L = luaL_newstate();
		luaL_openlibs(g_L);
		owns_lua_state = true;
	}
	else
	{
		Log::Message(Log::LT_INFO, "Loading Lua plugin using the provided Lua state.");
		owns_lua_state = false;
	}
	RegisterTypes(options);

	previous_document_element_instancer = Factory::GetElementInstancer("body");
	previous_event_listener_instancer = Factory::GetEventListenerInstancer();

	lua_document_element_instancer = new LuaDocumentElementInstancer();
	lua_event_listener_instancer = new LuaEventListenerInstancer();
	Factory::RegisterElementInstancer("body", lua_document_element_instancer);
	Factory::RegisterEventListenerInstancer(lua_event_listener_instancer);
	is_initialised = true;
}

void LuaPlugin::OnShutdown()
{
	if (is_initialised)
	{
		for (auto it = registered_tag_instancers.rbegin(); it != registered_tag_instancers.rend(); ++it)
		{
			if (Factory::GetElementInstancer(it->tag) == it->instancer)
				Factory::RegisterElementInstancer(it->tag, it->previous_instancer);
		}
		registered_tag_instancers.clear();

		if (lua_document_element_instancer && Factory::GetElementInstancer("body") == lua_document_element_instancer)
			Factory::RegisterElementInstancer("body", previous_document_element_instancer);
		if (lua_event_listener_instancer && Factory::GetEventListenerInstancer() == lua_event_listener_instancer)
			Factory::RegisterEventListenerInstancer(previous_event_listener_instancer);

		RMLUI_ASSERTMSG(!lua_document_element_instancer || lua_document_element_instancer->GetNumActiveDocuments() == 0,
			"All Lua documents must be destroyed before shutting down the Lua plugin.");

		delete lua_document_element_instancer;
		delete lua_event_listener_instancer;
		lua_document_element_instancer = nullptr;
		lua_event_listener_instancer = nullptr;
		previous_document_element_instancer = nullptr;
		previous_event_listener_instancer = nullptr;

		LuaRmlUiResetGlobalRefs();

		if (owns_lua_state && g_L)
			lua_close(g_L);

		is_initialised = false;
	}

	g_L = nullptr;
	if (g_instance == this)
		g_instance = nullptr;

	delete this;
}

void LuaPlugin::RegisterTagInstancer(const String& tag, ElementInstancer* instancer)
{
	const String tag_lower = StringUtilities::ToLower(tag);
	ElementInstancer* previous_instancer = Factory::GetElementInstancer(tag_lower);
	registered_tag_instancers.push_back(RegisteredTagInstancer{tag_lower, instancer, previous_instancer});
	Factory::RegisterElementInstancer(tag_lower, instancer);
}

static void RegisterTypes(const Options& options)
{
	RMLUI_ASSERT(g_L);
	lua_State* L = g_L;

	LuaType<Vector2i>::Register(L);
	LuaType<Vector2f>::Register(L);
	LuaType<Colourf>::Register(L);
	LuaType<Colourb>::Register(L);
	LuaType<Log>::Register(L);
	LuaType<ElementStyleProxy>::Register(L);
	LuaType<Element>::Register(L);
	// things that inherit from Element
	LuaType<Document>::Register(L);
	LuaType<ElementText>::Register(L);
	LuaType<ElementPtr>::Register(L);
	LuaType<Event>::Register(L);
	LuaType<Context>::Register(L);
	LuaType<LuaRmlUi>::Register(L);
	LuaType<ElementInstancer>::Register(L);
	// Proxy tables
	LuaType<ContextDocumentsProxy>::Register(L);
	LuaType<EventParametersProxy>::Register(L);
	LuaType<ElementAttributesProxy>::Register(L);
	LuaType<ElementChildNodesProxy>::Register(L);
	LuaType<RmlUiContextsProxy>::Register(L);
	OverrideLuaGlobalFunctions(L, options.replace_print);
	// push the global variable "rmlui" to use the "RmlUi" methods
	LuaRmlUiPushrmluiGlobal(L);

	// Control types
	LuaType<ElementForm>::Register(L);
	LuaType<ElementFormControl>::Register(L);
	// Inherits from ElementFormControl
	LuaType<ElementFormControlSelect>::Register(L);
	LuaType<ElementFormControlInput>::Register(L);
	LuaType<ElementFormControlTextArea>::Register(L);
	LuaType<ElementTabSet>::Register(L);
	// proxy tables
	LuaType<SelectOptionsProxy>::Register(L);
}

LuaPlugin* LuaPlugin::GetInstance()
{
	return g_instance;
}

lua_State* LuaPlugin::GetLuaState()
{
	return g_L;
}

} // namespace Lua
} // namespace Rml
