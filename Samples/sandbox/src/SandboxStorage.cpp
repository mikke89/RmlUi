#include "SandboxStorage.h"
#include <RmlUi/Core/Log.h>
#include <RmlUi/Core/StringUtilities.h>
#include <cstdio>

SandboxFileInterface::SandboxFileInterface(const Rml::String& root) : ShellFileInterface(root) {}

void SandboxFileInterface::SetWorkingDirectory(Rml::String directory)
{
	if (!directory.empty() && directory.back() != '/' && directory.back() != '\\')
		directory += '/';
	working_directory = std::move(directory);
	ClearLoadedFiles();
}

Rml::FileHandle SandboxFileInterface::Open(const Rml::String& path)
{
	loaded_files.push_back(path);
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
	if (std::fgetc(fp) == EOF && std::ferror(fp))
	{
		Close(handle);
		return {};
	}

	std::rewind(fp);
	return handle;
}

Rml::String LoadFile(const Rml::String& path)
{
	ShellFileInterface file_interface{""};
	Rml::String content;
	if (!file_interface.LoadFile(path, content))
		return {};
	return content;
}

bool SaveFile(const Rml::String& path, const Rml::String& content)
{
	FILE* file_handle = std::fopen(path.c_str(), "wb");
	if (!file_handle)
		return false;

	size_t written_bytes = std::fwrite(content.c_str(), 1, content.size(), file_handle);
	std::fclose(file_handle);
	return written_bytes == content.size();
}

Rml::UnorderedMap<Rml::String, Rml::String> LoadOptions(const Rml::String& path)
{
	Rml::String content = LoadFile(path);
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

		std::string key = Rml::StringUtilities::StripWhitespace(content.substr(line_index, separator_index - line_index));
		std::string value = Rml::StringUtilities::StripWhitespace(content.substr(value_index, end_line_index - value_index));
		result.emplace(std::move(key), std::move(value));

		if (end_line_index >= content.size())
			break;

		line_index = end_line_index + 1;
	}

	return result;
}

void SaveOptions(const Rml::String& path, const Rml::UnorderedMap<Rml::String, Rml::String>& options)
{
	Rml::String content;
	for (const auto& option : options)
	{
		content += option.first;
		content += '=';
		content += option.second;
		content += '\n';
	}

	if (!SaveFile(path, content))
		Rml::Log::Message(Rml::Log::LT_WARNING, "Failed to write options to file '%s'", path.c_str());
}
