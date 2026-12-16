#include "LuaEventListener.h"
#include <RmlUi/Core/Element.h>
#include <RmlUi/Lua/Interpreter.h>
#include <RmlUi/Lua/LuaType.h>
#include <RmlUi/Lua/Utilities.h>

namespace Rml {
namespace Lua {
typedef ElementDocument Document;

static int PushEventListenerFunctionsTable(lua_State* L)
{
	lua_getglobal(L, "EVENTLISTENERFUNCTIONS");
	if (!lua_istable(L, -1))
	{
		lua_pop(L, 1);
		lua_newtable(L);
		lua_pushvalue(L, -1);
		lua_setglobal(L, "EVENTLISTENERFUNCTIONS");
	}
	return lua_gettop(L);
}

LuaEventListener::LuaEventListener(const String& code, Element* element) : EventListener()
{
	// compose function
	String function = "return function (event,element,document) ";
	function.append(code);
	function.append(" end");

	// make sure there is an area to save the function
	lua_State* L = Interpreter::GetLuaState();
	if (!L)
		return;
	lua_state = L;
	int top = lua_gettop(L);
	int tbl = PushEventListenerFunctionsTable(L);
	lua_pushvalue(L, tbl);
	lua_table_ref = luaL_ref(L, LUA_REGISTRYINDEX);

	// compile,execute,and save the function
	if (!Interpreter::LoadString(function, code) || !Interpreter::ExecuteCall(0, 1))
	{
		luaL_unref(L, LUA_REGISTRYINDEX, lua_table_ref);
		lua_table_ref = LUA_NOREF;
		lua_settop(L, top);
		return;
	}

	luaFuncRef = luaL_ref(L, tbl); // creates a reference to the item at the top of the stack in to the table we just created
	lua_pop(L, 1);                 // pop the EVENTLISTENERFUNCTIONS table

	attached = element;
	if (element)
		owner_document = element->GetOwnerDocument();
	else
		owner_document = nullptr;
	strFunc = function;
	lua_settop(L, top);
}

// if it is passed in a Lua function
LuaEventListener::LuaEventListener(lua_State* L, int narg, Element* element)
{
	if (!L)
		return;
	lua_state = L;
	int top = lua_gettop(L);
	if (narg < 0)
		narg = top + narg + 1;
	const int tbl = PushEventListenerFunctionsTable(L);
	lua_pushvalue(L, tbl);
	lua_table_ref = luaL_ref(L, LUA_REGISTRYINDEX);
	lua_pushvalue(L, narg);
	luaFuncRef = luaL_ref(L, tbl); // put the function as a ref in to that table
	lua_pop(L, 1);                 // pop the EVENTLISTENERFUNCTIONS table

	attached = element;
	if (element)
		owner_document = element->GetOwnerDocument();
	else
		owner_document = nullptr;
	lua_settop(L, top);
}

LuaEventListener::~LuaEventListener()
{
	if (!lua_state || lua_table_ref == LUA_NOREF)
		return;
	// Remove the Lua function from its table
	lua_rawgeti(lua_state, LUA_REGISTRYINDEX, lua_table_ref);
	if (lua_istable(lua_state, -1) && luaFuncRef != LUA_NOREF)
		luaL_unref(lua_state, -1, luaFuncRef);
	lua_pop(lua_state, 1); // pop table
	luaL_unref(lua_state, LUA_REGISTRYINDEX, lua_table_ref);
}

void LuaEventListener::OnDetach(Element* /*element*/)
{
	// We consider this listener owned by its element, so we must delete ourselves when
	// we detach (probably because element was removed).
	delete this;
}

/// Process the incoming Event
void LuaEventListener::ProcessEvent(Event& event)
{
	// not sure if this is the right place to do this, but if the element we are attached to isn't a document, then
	// the 'owner_document' variable will be nullptr, because element->ower_document hasn't been set on the construction. We should
	// correct that
	if (!owner_document && attached)
		owner_document = attached->GetOwnerDocument();
	lua_State* L = lua_state;
	if (!L || L != Interpreter::GetLuaState() || lua_table_ref == LUA_NOREF || luaFuncRef == LUA_NOREF)
		return;
	int top = lua_gettop(L);

	// push the arguments
	lua_rawgeti(L, LUA_REGISTRYINDEX, lua_table_ref);
	if (!lua_istable(L, -1))
	{
		lua_settop(L, top);
		return;
	}
	lua_rawgeti(L, -1, luaFuncRef);
	LuaType<Event>::push(L, &event, false);
	LuaType<Element>::push(L, attached, false);
	LuaType<Document>::push(L, owner_document, false);

	Interpreter::ExecuteCall(3, 0); // call the function at the top of the stack with 3 arguments

	lua_settop(L, top);             // balanced stack makes Lua happy
}

} // namespace Lua
} // namespace Rml
