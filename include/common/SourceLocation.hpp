#ifndef BMINOR_SOURCE_LOCATION_HPP
#define BMINOR_SOURCE_LOCATION_HPP

#include <string>
#include <tuple>

namespace bminor {

struct SourceLocation {
    std::string filename;
    size_t line{1};
    size_t column{1};
    size_t byteOffset{0};

    SourceLocation() = default;
    SourceLocation(std::string file, size_t l, size_t c, size_t offset = 0)
        : filename(std::move(file)), line(l), column(c), byteOffset(offset) {}

    std::string toString() const {
        if (filename.empty()) {
            return std::to_string(line) + ":" + std::to_string(column);
        }
        return filename + ":" + std::to_string(line) + ":" + std::to_string(column);
    }

    bool operator==(const SourceLocation& other) const {
        return line == other.line && column == other.column &&
               byteOffset == other.byteOffset && filename == other.filename;
    }

    bool operator!=(const SourceLocation& other) const {
        return !(*this == other);
    }

    bool operator<(const SourceLocation& other) const {
        return std::tie(filename, line, column, byteOffset) <
               std::tie(other.filename, other.line, other.column, other.byteOffset);
    }
};

struct SourceSpan {
    SourceLocation start;
    SourceLocation end;

    SourceSpan() = default;
    SourceSpan(SourceLocation s, SourceLocation e) : start(std::move(s)), end(std::move(e)) {}
};

} // namespace bminor

#endif // BMINOR_SOURCE_LOCATION_HPP
