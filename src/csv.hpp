#pragma once

#include <filesystem>
#include <stdexcept>
#include <string>
#include <vector>

// A problem in a file the user can fix; the message says where.
struct FileError : std::runtime_error {
    using std::runtime_error::runtime_error;
};

struct CsvRow {
    int line;  // 1-based line number in the file, for error messages
    std::vector<std::string> cells;
};

struct CsvTable {
    char delimiter;  // ',' or ';' (Excel uses ';' in many languages, e.g. Czech)
    std::vector<CsvRow> rows;
};

// Parse CSV text: quoted cells, "" inside quotes, CRLF line ends, a UTF-8 BOM.
// The delimiter is guessed from the first line. Rows with only empty cells are skipped.
// Throws FileError (naming `source`) if a quote is never closed.
CsvTable parseCsv(const std::string& text, const std::string& source);

std::string readTextFile(const std::filesystem::path& file);  // throws FileError

// Quote a value if it contains the delimiter, a quote or a line break.
std::string csvField(const std::string& value, char delimiter = ',');

std::string trim(const std::string& text);
std::string lower(std::string text);
