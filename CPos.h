/**
 * @file CPos.h
 * @brief Cell Position class for spreadsheet cell identification
 * 
 * This file contains the CPos class which represents a cell position
 * in a spreadsheet using Excel-style notation (e.g., "A1", "B$2", "$C$3").
 */

#pragma once
#include <string_view>
#include <string>

/**
 * @class CPos
 * @brief Represents a cell position in a spreadsheet
 * 
 * Cells are identified using standard spreadsheet notation where columns
 * are represented by letters (A-Z, AA-ZZ, etc.) and rows by numbers (0-based).
 * The class handles conversion between string notation and internal numeric representation.
 */
class CPos {
public:
    /**
     * @brief Construct a CPos from a string representation
     * @param str Cell identifier string (e.g., "A1", "$B$2")
     * @throws std::invalid_argument if the string is not a valid cell identifier
     */
    CPos(std::string_view str) {
        auto splitString = splitPosition(str);
        m_col = convertColumnToSizeT(splitString.first);
        m_row = std::stoul(splitString.second);
    }

    /**
     * @brief Construct a CPos from numeric column and row indices
     * @param col Column index (0-based)
     * @param row Row index (0-based)
     */
    CPos(size_t col, size_t row) {
        m_col = col;
        m_row = row;
    }

    /**
     * @brief Less-than comparison operator for use in ordered containers
     */
    bool operator<(const CPos& other) const {
        if (m_row < other.m_row) {
            return true;
        }
        if (m_row == other.m_row && m_col < other.m_col) {
            return true;
        }
        return false;
    }

    /**
     * @brief Equality comparison operator
     */
    bool operator==(const CPos& other) const {
        return m_row == other.m_row && m_col == other.m_col;
    }

    /**
     * @brief Split a cell reference string into column and row parts
     * @param str The cell reference string (e.g., "A1", "$B$2")
     * @return Pair of strings: (column part, row part)
     */
    static std::pair<std::string, std::string> splitPosition(const std::string_view& str) {
        size_t pos = 0;
        while ((pos < str.size() && isalpha(str[pos])) || str[pos] == '$') {
            ++pos;
        }

        return {std::string(str.substr(0, pos)), std::string(str.substr(pos))};
    }

    /**
     * @brief Convert a column letter string to a numeric index
     * @param column Column string (e.g., "A", "AB", "ZZ")
     * @return 0-based column index
     */
    static size_t convertColumnToSizeT(const std::string& column) {
        size_t result = 0;
        for (const auto& ch : column) {
            result = result * 26 + (std::toupper(ch) - 'A' + 1);
        }
        return result - 1;
    }

    /**
     * @brief Convert a numeric column index to a letter string
     * @param column 0-based column index
     * @return Column string (e.g., "A", "AB", "ZZ")
     */
    static std::string convertSizeTToColumn(size_t column) {
        std::string result;
        do {
            char letter = 'A' + (column % 26);
            result.insert(result.begin(), letter);
            column /= 26;
        } while (column-- > 0);
        return result;
    }

    /**
     * @brief Calculate the column difference between two positions
     */
    static int colDiff(const CPos& src, const CPos& other) {
        return src.column() - other.column();
    }

    /**
     * @brief Calculate the row difference between two positions
     */
    static int rowDiff(const CPos& src, const CPos& other) {
        return src.row() - other.row();
    }

    /**
     * @brief Move the cell position by the specified offsets
     * @param vertical Row offset (positive = down)
     * @param horizontal Column offset (positive = right)
     */
    void move(int vertical, int horizontal) {
        if(horizontal > 0 || abs(horizontal) <= m_col) {
            m_col += horizontal;
        }
        if(vertical > 0 || abs(vertical) <= m_row) {
            m_row += vertical;
        }
    }

    /** @brief Get the column index */
    size_t column() const {
        return m_col;
    }

    /** @brief Get the row index */
    size_t row() const {
        return m_row;
    }

private:
    size_t m_col;  ///< Column index (0-based)
    size_t m_row;  ///< Row index (0-based)
};

/**
 * @struct CPosHash
 * @brief Hash functor for CPos, enabling use in unordered containers
 */
struct CPosHash {
    std::size_t operator () (const CPos &p) const {
        auto h1 = std::hash<size_t>{}(p.column());
        auto h2 = std::hash<size_t>{}(p.row());

        return h1 ^ h2;
    }
};