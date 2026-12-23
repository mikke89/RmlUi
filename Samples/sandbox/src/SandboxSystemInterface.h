#pragma once

#include "SandboxWeb.h"
#include <RmlUi/Core/SystemInterfaceProxy.h>

/**
    Custom interface to intercept logs, acts as proxy to upstream system interface.
 */
class SandboxSystemInterface : public Rml::SystemInterfaceProxy {
public:
	SandboxSystemInterface(Rml::SystemInterface* upstream) : Rml::SystemInterfaceProxy(upstream) {}

	struct Message {
		Rml::Log::Type type;
		Rml::String text;
	};

	bool LogMessage(Rml::Log::Type type, const Rml::String& message) override
	{
		if (messages.size() >= max_messages)
			messages.erase(messages.begin());

		messages.push_back(Message{type, message});

		return upstream->LogMessage(type, message);
	}

	Rml::Vector<Message> PopMessages() { return std::exchange(messages, {}); }

#ifdef RMLUI_PLATFORM_EMSCRIPTEN
	// The browser's clipboard can only be accessed by the page during user interaction, see 'SandboxWeb'.
	void SetClipboardText(const Rml::String& text) override { SandboxWeb::SetClipboardText(text); }
	void GetClipboardText(Rml::String& text) override { SandboxWeb::GetClipboardText(text); }
#endif

private:
	static constexpr size_t max_messages = 200;

	Rml::Vector<Message> messages;
};
