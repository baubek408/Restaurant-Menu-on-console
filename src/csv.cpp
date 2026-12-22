#include "csv.hpp"

#include <algorithm>
#include <cctype>
#include <fstream>
#include <sstream>

namespace {

char guessDelimiter(const std::string& text) {
    const std::string firstLine = text.substr(0, text.find('\n'));
    const auto commas = std::count(firstLine.begin(), firstLine.end(), ',');
    const auto semicolons = std::count(firstLine.begin(), firstLine.end(), ';');
    return semicolons > commas ? ';' : ',';
}

bool allEmpty(const std::vector<std::string>& cells) {
    return std::all_of(cells.begin(), cells.end(),
                       [](const std::string& cell) { return trim(cell).empty(); });
}

}  // namespace

std::string trim(const std::string& text) {
    const auto isSpace = [](unsigned char c) { return std::isspace(c) != 0; };
    std::size_t begin = 0;
    std::size_t end = text.size();
    while (begin < end && isSpace(text[begin])) {
        ++begin;
    }
    while (end > begin && isSpace(text[end - 1])) {
        --end;
    }
    return text.substr(begin, end - begin);
}

std::string lower(std::string text) {
    for (char& c : text) {
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    }
    return text;
}

CsvTable parseCsv(const std::string& input, const std::string& source) {
    const std::string bom = "\xEF\xBB\xBF";
    const std::string text = input.compare(0, bom.size(), bom) == 0 ? input.substr(bom.size()) : input;

    CsvTable table{guessDelimiter(text), {}};
    std::vector<std::string> cells;
    std::string cell;
    bool quoted = false;
    int line = 1;
    int rowLine = 1;

    const auto endRow = [&] {
        cells.push_back(cell);
        cell.clear();
        if (!allEmpty(cells)) {
            table.rows.push_back({rowLine, cells});
        }
        cells.clear();
    };

    for (std::size_t i = 0; i < text.size(); ++i) {
        const char c = text[i];
        if (quoted) {
            if (c == '"' && i + 1 < text.size() && text[i + 1] == '"') {
                cell += '"';
                ++i;
            } else if (c == '"') {
                quoted = false;
            } else {
                if (c == '\n') {
                    ++line;
                }
                cell += c;
            }
        } else if (c == '"') {
            quoted = true;
        } else if (c == table.delimiter) {
            cells.push_back(cell);
            cell.clear();
        } else if (c == '\n') {
            endRow();
            rowLine = ++line;
        } else if (c != '\r') {
            cell += c;
        }
    }
    if (quoted) {
        throw FileError(source + ", line " + std::to_string(rowLine) +
                        ": a quote (\") is opened but never closed.");
    }
    if (!cell.empty() || !cells.empty()) {
        endRow();
    }
    return table;
}

std::string readTextFile(const std::filesystem::path& file) {
    std::ifstream in(file, std::ios::binary);
    if (!in) {
        throw FileError("Cannot open " + file.string() + ".");
    }
    std::ostringstream content;
    content << in.rdbuf();
    return content.str();
}

std::string csvField(const std::string& value, char delimiter) {
    if (value.find_first_of(std::string("\"\r\n") + delimiter) == std::string::npos) {
        return value;
    }
    std::string quoted = "\"";
    for (char c : value) {
        quoted += c;
        if (c == '"') {
            quoted += '"';
        }
    }
    return quoted + "\"";
}
