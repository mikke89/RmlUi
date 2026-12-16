#include "LuaPlugin.h"
#include <RmlUi/Core/Core.h>
#include <RmlUi/Core/Log.h>
#include <RmlUi/Lua/Lua.h>

namespace Rml {
namespace Lua {

void Initialise()
{
	::Rml::Lua::Initialise(nullptr);
}

void Initialise(lua_State* lua_state, const Options& options)
{
	if (LuaPlugin::GetInstance() != nullptr)
	{
		Log::Message(Log::LT_WARNING, "Unable to initialise Lua plugin, already initialised!");
		return;
	}

	::Rml::RegisterPlugin(new LuaPlugin(lua_state, options));
}

void Shutdown()
{
	LuaPlugin* plugin = LuaPlugin::GetInstance();
	if (!plugin)
	{
		Log::Message(Log::LT_WARNING, "Unable to shutdown Lua plugin, it was not initialised!");
		return;
	}

	::Rml::UnregisterPlugin(plugin);

	// If Rml::Initialise() has not been called yet, UnregisterPlugin() removes the plugin without calling OnShutdown().
	if (LuaPlugin::GetInstance() == plugin)
		plugin->OnShutdown();
}

} // namespace Lua
} // namespace Rml
