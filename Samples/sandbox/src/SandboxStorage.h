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

	const Rml::String& GetWorkingDirectory() const { return working_directory; }

private:
	Rml::FileHandle OpenFile(const Rml::String& path);

	Rml::String working_directory;
};

// Persistent storage of named items, as files in the working directory or in the browser's local storage.
Rml::String LoadStorage(const Rml::String& name);
void SaveStorage(const Rml::String& name, const Rml::String& content);
void RemoveStorage(const Rml::String& name);

Rml::UnorderedMap<Rml::String, Rml::String> LoadOptions(const Rml::String& name);
void SaveOptions(const Rml::String& name, const Rml::UnorderedMap<Rml::String, Rml::String>& options);
