#include "include/file.h"

File::File(const std::string& filename, File::Mode mode) {
    switch (mode) {
    case File::Mode::WRITE: file.open(filename, std::ios::out); break;
    case File::Mode::READ: file.open(filename, std::ios::in); break;
    }
}

void File::writeln(const std::string& buf) { file << buf << '\n'; }

std::string File::readln() {
    if (!file) return "";
    std::string line;
    std::getline(file, line);
    return line;
}
