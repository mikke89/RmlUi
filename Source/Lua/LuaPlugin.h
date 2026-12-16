#pragma once

#include <RmlUi/Core/Plugin.h>
#include <RmlUi/Lua/Header.h>
#include <RmlUi/Lua/Lua.h>

typedef struct lua_State lua_State;

namespace Rml {

class ElementInstancer;
class EventListenerInstancer;

namespace Lua {

class LuaDocumentElementInstancer;
class LuaEventListenerInstancer;

/**
    This initializes the Lua interpreter, and has functions to load the scripts or
    call functions that exist in Lua.
*/
class RMLUILUA_API LuaPlugin : public Plugin {
public:
	LuaPlugin(lua_State* lua_state, const Options& options);

	static LuaPlugin* GetInstance();
	static lua_State* GetLuaState();

	void RegisterTagInstancer(const String& tag, ElementInstancer* instancer);

	void OnShutdown() override;

private:
	struct RegisteredTagInstancer {
		String tag;
		ElementInstancer* instancer = nullptr;
		ElementInstancer* previous_instancer = nullptr;
	};

	int GetEventClasses() override;

	void OnInitialise() override;

	LuaDocumentElementInstancer* lua_document_element_instancer = nullptr;
	LuaEventListenerInstancer* lua_event_listener_instancer = nullptr;
	ElementInstancer* previous_document_element_instancer = nullptr;
	EventListenerInstancer* previous_event_listener_instancer = nullptr;
	Vector<RegisteredTagInstancer> registered_tag_instancers;
	bool is_initialised = false;
	bool owns_lua_state = false;
	Options options;
};

} // namespace Lua
} // namespace Rml
