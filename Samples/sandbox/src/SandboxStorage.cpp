#include "SandboxStorage.h"
#include "SandboxWeb.h"
#include <RmlUi/Core/Log.h>
#include <RmlUi/Core/StringUtilities.h>
#include <cstdio>

#ifdef RMLUI_PLATFORM_EMSCRIPTEN
	#include <sys/stat.h>
#endif

SandboxFileInterface::SandboxFileInterface(const Rml::String& root) : ShellFileInterface(root) {}

void SandboxFileInterface::SetWorkingDirectory(Rml::String directory)
{
	if (!directory.empty() && directory.back() != '/' && directory.back() != '\\')
		directory += '/';
	working_directory = std::move(directory);
}

Rml::FileHandle SandboxFileInterface::Open(const Rml::String& path)
{
	if (!working_directory.empty())
	{
		if (Rml::FileHandle handle = OpenFile(working_directory + path))
			return handle;
	}
	return OpenFile(path);
}

Rml::FileHandle SandboxFileInterface::OpenFile(const Rml::String& path)
{
	Rml::FileHandle handle = ShellFileInterface::Open(path);
	if (!handle)
		return {};

	// Check for non-regular files that can be opened, but which fail when reading from them.
	FILE* fp = (FILE*)handle;

#ifdef RMLUI_PLATFORM_EMSCRIPTEN
	// Emscripten's device files can open browser prompts or halt the program, don't let shared documents refer to them.
	struct stat file_info = {};
	if (fstat(fileno(fp), &file_info) != 0 || !S_ISREG(file_info.st_mode))
	{
		Close(handle);
		return {};
	}
#endif

	if (std::fgetc(fp) == EOF && std::ferror(fp))
	{
		Close(handle);
		return {};
	}

	std::rewind(fp);
	return handle;
}

Rml::String LoadStorage(const Rml::String& name)
{
	if (SandboxWeb::is_browser)
		return SandboxWeb::LoadStorageItem(name);

	ShellFileInterface file_interface{""};
	Rml::String content;
	if (!file_interface.LoadFile(name, content))
		return {};
	return content;
}

void SaveStorage(const Rml::String& name, const Rml::String& content)
{
	if (SandboxWeb::is_browser)
	{
		SandboxWeb::SaveStorageItem(name, content);
		return;
	}

	bool success = false;
	if (FILE* file_handle = std::fopen(name.c_str(), "wb"))
	{
		success = (std::fwrite(content.c_str(), 1, content.size(), file_handle) == content.size());
		std::fclose(file_handle);
	}

	if (!success)
		Rml::Log::Message(Rml::Log::LT_WARNING, "Failed to write sandbox storage to file '%s'", name.c_str());
}

void RemoveStorage(const Rml::String& name)
{
	if (SandboxWeb::is_browser)
		SandboxWeb::RemoveStorageItem(name);
	else
		std::remove(name.c_str());
}

Rml::UnorderedMap<Rml::String, Rml::String> LoadOptions(const Rml::String& name)
{
	Rml::String content = LoadStorage(name);
	if (content.empty())
		return {};

	Rml::UnorderedMap<Rml::String, Rml::String> result;

	size_t line_index = 0;
	while (true)
	{
		size_t separator_index = content.find('=', line_index);

		if (separator_index >= content.size())
			break;

		size_t value_index = separator_index + 1;

		size_t end_line_index = content.find('\n', value_index);
		if (end_line_index == Rml::String::npos)
			end_line_index = content.size();

		Rml::String key = Rml::StringUtilities::StripWhitespace(content.substr(line_index, separator_index - line_index));
		Rml::String value = Rml::StringUtilities::StripWhitespace(content.substr(value_index, end_line_index - value_index));
		result.emplace(std::move(key), std::move(value));

		if (end_line_index >= content.size())
			break;

		line_index = end_line_index + 1;
	}

	return result;
}

void SaveOptions(const Rml::String& name, const Rml::UnorderedMap<Rml::String, Rml::String>& options)
{
	Rml::String content;
	for (const auto& option : options)
	{
		content += option.first;
		content += '=';
		content += option.second;
		content += '\n';
	}

	SaveStorage(name, content);
}
