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

    bool isBefore(size_t l, size_t c) const {
        return line < l || (line == l && column < c);
    }

    bool isBeforeOrAt(size_t l, size_t c) const {
        return line < l || (line == l && column <= c);
    }

    bool isAfter(size_t l, size_t c) const {
        return line > l || (line == l && column > c);
    }

    bool isAfterOrAt(size_t l, size_t c) const {
        return line > l || (line == l && column >= c);
    }

    static SourceLocation advanceColumns(const SourceLocation& loc, size_t cols) {
        return SourceLocation(loc.filename, loc.line, loc.column + cols, loc.byteOffset + cols);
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

    bool isValid() const {
        return start.line > 0 && end.line > 0 && !end.isBefore(start.line, start.column);
    }

    /// Inclusive containment check for 1-indexed (line, column)
    bool contains(size_t line, size_t column) const {
        if (!isValid()) return false;
        return start.isBeforeOrAt(line, column) && end.isAfterOrAt(line, column);
    }

    bool contains(const SourceLocation& loc) const {
        return contains(loc.line, loc.column);
    }

    /// Half-open containment [start, end)
    bool containsExclusiveEnd(size_t line, size_t column) const {
        if (!isValid()) return false;
        return start.isBeforeOrAt(line, column) && end.isAfter(line, column);
    }
};

} // namespace bminor

#endif // BMINOR_SOURCE_LOCATION_HPP
