#pragma once

#include <RmlUi/Core/Types.h>
#include <ShellFileInterface.h>

/**
    File interface which first resolves paths against a user-provided working directory. Falls back to the shell
    behavior to make the sandbox's own assets available to the loaded document.
 */
class SandboxFileInterface : public ShellFileInterface {
public:
	SandboxFileInterface(const Rml::String& root);

	void SetWorkingDirectory(Rml::String directory);

	Rml::FileHandle Open(const Rml::String& path) override;

	const Rml::StringList& GetLoadedFiles() const { return loaded_files; }
	void ClearLoadedFiles() { loaded_files.clear(); }
	const Rml::String& GetWorkingDirectory() const { return working_directory; }

private:
	Rml::FileHandle OpenFile(const Rml::String& path);

	Rml::String working_directory;
	Rml::StringList loaded_files;
};

Rml::String LoadFile(const Rml::String& path);
bool SaveFile(const Rml::String& path, const Rml::String& content);

Rml::UnorderedMap<Rml::String, Rml::String> LoadOptions(const Rml::String& path);
void SaveOptions(const Rml::String& path, const Rml::UnorderedMap<Rml::String, Rml::String>& options);
