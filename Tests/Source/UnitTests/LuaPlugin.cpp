#include "../Common/TestsShell.h"
#include <RmlUi/Core/Context.h>
#include <RmlUi/Core/Core.h>
#include <RmlUi/Core/Element.h>
#include <RmlUi/Core/ElementDocument.h>
#include <RmlUi/Core/ElementInstancer.h>
#include <RmlUi/Core/EventListener.h>
#include <RmlUi/Core/EventListenerInstancer.h>
#include <RmlUi/Core/Factory.h>
#include <RmlUi/Core/FontEngineInterface.h>
#include <RmlUi/Lua/IncludeLua.h>
#include <RmlUi/Lua/Interpreter.h>
#include <RmlUi/Lua/Lua.h>
#include <doctest.h>

using namespace Rml;

namespace {

class CountingEventListener final : public EventListener {
public:
	explicit CountingEventListener(int* counter) : counter(counter) {}
	void ProcessEvent(Event& /*event*/) override { ++(*counter); }
	void OnDetach(Element* /*element*/) override { delete this; }

private:
	int* counter = nullptr;
};

class CountingEventListenerInstancer final : public EventListenerInstancer {
public:
	EventListener* InstanceEventListener(const String& /*value*/, Element* /*element*/) override
	{
		return new CountingEventListener(&dispatch_count);
	}

	int dispatch_count = 0;
};

} // namespace

TEST_CASE("lua.plugin.shutdown_and_reinitialise_external_state")
{
	Context* context = TestsShell::GetContext(false);
	REQUIRE(context);

	ElementInstancer* default_body_instancer = Factory::GetElementInstancer("body");
	REQUIRE(default_body_instancer);
	CHECK(Factory::GetEventListenerInstancer() == nullptr);

	const FontFaceHandle font_before =
		GetFontEngineInterface()->GetFontFaceHandle("latolatin", Style::FontStyle::Normal, Style::FontWeight::Normal, 16);
	REQUIRE(font_before != 0);

	// First Lua state: inline script, onclick listener, key enums, and custom Lua tag registration.
	lua_State* L1 = luaL_newstate();
	REQUIRE(L1);
	luaL_openlibs(L1);
	Rml::Lua::Initialise(L1);

	CHECK(Rml::Lua::Interpreter::GetLuaState() == L1);
	CHECK(Factory::GetElementInstancer("body") != default_body_instancer);
	CHECK(Factory::GetEventListenerInstancer() != nullptr);

	const String lua_doc_rml = R"(
<rml>
<head>
	<title>Lua Doc</title>
	<script>
		state_marker = "state_one"
		clicks = 0
		custom_instanced = 0
		custom_instancer = ElementInstancer.new(function(tag)
			custom_instanced = custom_instanced + 1
			return rmlui.contexts[1].documents[1]:CreateElement("div")
		end)
		rmlui:RegisterTag("lua-custom-tag", custom_instancer)
	</script>
</head>
<body>
	<div id="host" />
	<button id="btn" onclick="clicks = clicks + 1" />
</body>
</rml>
)";
	ElementDocument* doc1 = context->LoadDocumentFromMemory(lua_doc_rml);
	REQUIRE(doc1);

	Element* host1 = doc1->GetElementById("host");
	REQUIRE(host1);
	host1->SetInnerRML("<lua-custom-tag id=\"custom\" />");
	REQUIRE(doc1->GetElementById("custom"));

	Element* btn1 = doc1->GetElementById("btn");
	REQUIRE(btn1);
	btn1->DispatchEvent(EventId::Click, Dictionary());

	lua_getglobal(L1, "clicks");
	CHECK(lua_tointeger(L1, -1) == 1);
	lua_pop(L1, 1);

	lua_getglobal(L1, "custom_instanced");
	CHECK(lua_tointeger(L1, -1) == 1);
	lua_pop(L1, 1);

	CHECK(Rml::Lua::Interpreter::DoString("key_ok = (rmlui.key_identifier.A ~= nil and rmlui.key_modifier.CTRL ~= nil)"));
	lua_getglobal(L1, "key_ok");
	CHECK(lua_toboolean(L1, -1) == 1);
	lua_pop(L1, 1);

	// Unload and flush documents before shutting down the Lua plugin.
	doc1->Close();
	context->Update();

	Rml::Lua::Shutdown();
	lua_close(L1);

	CHECK(Rml::Lua::Interpreter::GetLuaState() == nullptr);
	CHECK(Factory::GetElementInstancer("body") == default_body_instancer);
	CHECK(Factory::GetEventListenerInstancer() == nullptr);

	// Core UI still works with Lua detached, and previously Lua-registered tags no longer point to freed instancers.
	const String plain_rml = R"rml(
<rml>
<head><title>Plain Doc</title></head>
<body>
	<lua-custom-tag id="plain_custom" />
	<button id="plain_btn" onclick="not_evaluated()" />
</body>
</rml>
)rml";
	ElementDocument* plain_doc = context->LoadDocumentFromMemory(plain_rml);
	REQUIRE(plain_doc);
	REQUIRE(plain_doc->GetElementById("plain_custom"));
	REQUIRE(plain_doc->GetElementById("plain_btn"));
	plain_doc->GetElementById("plain_btn")->DispatchEvent(EventId::Click, Dictionary());
	plain_doc->Close();
	context->Update();

	// Font face handle remains valid in Core across Lua teardown.
	const FontFaceHandle font_after =
		GetFontEngineInterface()->GetFontFaceHandle("latolatin", Style::FontStyle::Normal, Style::FontWeight::Normal, 16);
	CHECK(font_after == font_before);

	// Second isolated Lua state works cleanly on the same Core instance.
	lua_State* L2 = luaL_newstate();
	REQUIRE(L2);
	luaL_openlibs(L2);
	Rml::Lua::Initialise(L2);

	CHECK(Rml::Lua::Interpreter::GetLuaState() == L2);
	lua_getglobal(L2, "state_marker");
	CHECK(lua_isnil(L2, -1));
	lua_pop(L2, 1);

	const String lua_doc2_rml = R"(
<rml>
<head>
	<title>Lua Doc 2</title>
	<script>
		clicks = 10
	</script>
</head>
<body>
	<button id="btn2" onclick="clicks = clicks + 5" />
</body>
</rml>
)";
	ElementDocument* doc2 = context->LoadDocumentFromMemory(lua_doc2_rml);
	REQUIRE(doc2);
	Element* btn2 = doc2->GetElementById("btn2");
	REQUIRE(btn2);
	btn2->DispatchEvent(EventId::Click, Dictionary());

	lua_getglobal(L2, "clicks");
	CHECK(lua_tointeger(L2, -1) == 15);
	lua_pop(L2, 1);

	// Full Rml::Shutdown() automatically shuts down the active Lua plugin.
	TestsShell::ShutdownShell();
	CHECK(Rml::Lua::Interpreter::GetLuaState() == nullptr);
	lua_close(L2);
}

TEST_CASE("lua.plugin.restores_previous_event_listener_instancer")
{
	Context* context = TestsShell::GetContext(false);
	REQUIRE(context);

	CountingEventListenerInstancer custom_instancer;
	Factory::RegisterEventListenerInstancer(&custom_instancer);
	CHECK(Factory::GetEventListenerInstancer() == &custom_instancer);

	Rml::Lua::Initialise();
	CHECK(Factory::GetEventListenerInstancer() != &custom_instancer);
	CHECK(Factory::GetEventListenerInstancer() != nullptr);

	Rml::Lua::Shutdown();
	CHECK(Factory::GetEventListenerInstancer() == &custom_instancer);

	const String rml = R"(
<rml>
<head><title>Custom Instancer</title></head>
<body><button id="btn" onclick="custom_action" /></body>
</rml>
)";
	ElementDocument* document = context->LoadDocumentFromMemory(rml);
	REQUIRE(document);
	Element* btn = document->GetElementById("btn");
	REQUIRE(btn);
	btn->DispatchEvent(EventId::Click, Dictionary());
	CHECK(custom_instancer.dispatch_count == 1);

	document->Close();
	context->Update();
	Factory::RegisterEventListenerInstancer(nullptr);
	TestsShell::ShutdownShell();
}

TEST_CASE("lua.plugin.owned_state_and_guards")
{
	// Pre-Rml::Initialise() register + shutdown should clean up without touching Factory or leaking.
	Rml::Lua::Initialise();
	Rml::Lua::Shutdown();
	CHECK(Rml::Lua::Interpreter::GetLuaState() == nullptr);

	Context* context = TestsShell::GetContext(false);
	REQUIRE(context);

	// Shutdown before initialise logs a warning and does not crash.
	TestsShell::SetNumExpectedWarnings(1);
	Rml::Lua::Shutdown();
	TestsShell::SetNumExpectedWarnings(0);

	// Repeated owned-state init/shutdown cycles.
	for (int cycle = 0; cycle < 4; ++cycle)
	{
		Rml::Lua::Initialise();
		lua_State* L = Rml::Lua::Interpreter::GetLuaState();
		REQUIRE(L);

		if (cycle == 0)
		{
			// Duplicate initialise while already initialised logs a warning and preserves the active state.
			TestsShell::SetNumExpectedWarnings(1);
			Rml::Lua::Initialise();
			TestsShell::SetNumExpectedWarnings(0);
			CHECK(Rml::Lua::Interpreter::GetLuaState() == L);
		}

		const String rml = R"(
<rml>
<head><title>Cycle</title><script>cycle_val = (cycle_val or 0) + 1</script></head>
<body><button id="btn" onclick="cycle_val = cycle_val + 10" /></body>
</rml>
)";
		ElementDocument* document = context->LoadDocumentFromMemory(rml);
		REQUIRE(document);
		document->GetElementById("btn")->DispatchEvent(EventId::Click, Dictionary());

		lua_getglobal(L, "cycle_val");
		CHECK(lua_tointeger(L, -1) == 11);
		lua_pop(L, 1);

		document->Close();
		context->Update();

		Rml::Lua::Shutdown();
		CHECK(Rml::Lua::Interpreter::GetLuaState() == nullptr);
	}

	TestsShell::ShutdownShell();
}
