#pragma once
#include <filesystem>
#include <string>
namespace apptraverse::example::shared_editor {
// No diagnostics include input bytes. File mode rejects readable-to-others
// credentials; stdin temporarily disables terminal echo when a terminal exists.
bool ReadPrivateFile(std::filesystem::path const&, std::size_t maximum, std::string&);
bool ReadPrivateStdin(std::size_t maximum, std::string&, bool line = false);
void WipePrivate(std::string&);
}
