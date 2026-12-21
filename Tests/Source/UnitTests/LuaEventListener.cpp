#include "../Common/TestsShell.h"
#include <RmlUi/Core/Context.h>
#include <RmlUi/Core/Core.h>
#include <RmlUi/Core/Element.h>
#include <RmlUi/Core/ElementDocument.h>
#include <RmlUi/Lua/IncludeLua.h>
#include <RmlUi/Lua/Interpreter.h>
#include <RmlUi/Lua/Lua.h>
#include <doctest.h>

using namespace Rml;

TEST_CASE("lua.event_listener.invalid_inline_code")
{
	Context* context = TestsShell::GetContext(false);
	REQUIRE(context);

	lua_State* L = luaL_newstate();
	REQUIRE(L);
	luaL_openlibs(L);
	Rml::Lua::Initialise(L);

	const int stack_before = lua_gettop(L);

	// Invalid Lua syntax in an inline event attribute logs one compile warning,
	// leaves the Lua stack balanced, and does not error again when the event fires.
	TestsShell::SetNumExpectedWarnings(1);
	const String rml = R"(
<rml>
<head><title>Invalid Listener</title></head>
<body>
	<button id="bad" onclick="function (" />
</body>
</rml>
)";
	ElementDocument* document = context->LoadDocumentFromMemory(rml);
	TestsShell::SetNumExpectedWarnings(0);
	REQUIRE(document);
	CHECK(lua_gettop(L) == stack_before);

	Element* button = document->GetElementById("bad");
	REQUIRE(button);
	button->DispatchEvent(EventId::Click, Dictionary());
	CHECK(lua_gettop(L) == stack_before);

	document->Close();
	context->Update();
	CHECK(lua_gettop(L) == stack_before);

	TestsShell::ShutdownShell();
	lua_close(L);
}

TEST_CASE("lua.event_listener.global_table_overwritten")
{
	Context* context = TestsShell::GetContext(false);
	REQUIRE(context);

	lua_State* L = luaL_newstate();
	REQUIRE(L);
	luaL_openlibs(L);
	Rml::Lua::Initialise(L);

	const int stack_before = lua_gettop(L);

	const String rml = R"(
<rml>
<head>
	<title>Listener Table</title>
	<script>
		inline_clicks = 0
		func_clicks = 0
		function attach_func_listener(el)
			el:AddEventListener('click', function()
				func_clicks = func_clicks + 1
			end)
		end
	</script>
</head>
<body>
	<button id="inline_btn" onclick="inline_clicks = inline_clicks + 1" />
	<button id="func_btn" />
</body>
</rml>
)";
	ElementDocument* document = context->LoadDocumentFromMemory(rml);
	REQUIRE(document);
	CHECK(Rml::Lua::Interpreter::DoString("attach_func_listener(rmlui.contexts[1].documents[1]:GetElementById('func_btn'))"));

	SUBCASE("cleared_to_nil")
	{
		CHECK(Rml::Lua::Interpreter::DoString("EVENTLISTENERFUNCTIONS = nil"));
	}
	SUBCASE("overwritten_with_non_table")
	{
		CHECK(Rml::Lua::Interpreter::DoString("EVENTLISTENERFUNCTIONS = 42"));
	}

	Element* inline_btn = document->GetElementById("inline_btn");
	Element* func_btn = document->GetElementById("func_btn");
	REQUIRE(inline_btn);
	REQUIRE(func_btn);

	inline_btn->DispatchEvent(EventId::Click, Dictionary());
	func_btn->DispatchEvent(EventId::Click, Dictionary());

	// Creating another inline listener after the global was cleared/overwritten should also work.
	document->SetInnerRML(document->GetInnerRML() + "<button id=\"late_btn\" onclick=\"inline_clicks = inline_clicks + 10\" />");
	Element* late_btn = document->GetElementById("late_btn");
	REQUIRE(late_btn);
	late_btn->DispatchEvent(EventId::Click, Dictionary());

	lua_getglobal(L, "inline_clicks");
	CHECK(lua_tointeger(L, -1) == 11);
	lua_pop(L, 1);

	lua_getglobal(L, "func_clicks");
	CHECK(lua_tointeger(L, -1) == 1);
	lua_pop(L, 1);

	document->Close();
	context->Update();
	CHECK(lua_gettop(L) == stack_before);

	TestsShell::ShutdownShell();
	lua_close(L);
}
