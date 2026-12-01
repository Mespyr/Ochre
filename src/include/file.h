#pragma once

#include <fstream>
#include <string>

class File {
  public:
    enum class Mode { READ, WRITE };

    File(const std::string& filename, Mode mode);

    // true while the file is open and no read/write has failed
    explicit           operator bool() const { return static_cast<bool>(file); }
    [[nodiscard]] bool exists() const { return static_cast<bool>(file); }

    void                      writeln(const std::string& buf);
    [[nodiscard]] std::string readln();

  private:
    std::fstream file;
};
