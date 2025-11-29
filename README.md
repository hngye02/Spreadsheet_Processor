# Spreadsheet Processor

A high-performance spreadsheet engine implemented in modern C++ with support for formulas, cell references, cyclic dependency detection, and file serialization.

## 📋 Overview

This project implements a fully-featured spreadsheet processor similar to Microsoft Excel or Google Sheets. It was developed as a programming assignment demonstrating advanced C++ concepts including:

## ✨ Features

### Core Functionality
- **Cell Operations** - Set, get, and copy cell values
- **Formula Support** - Excel-like formulas with `=` prefix (e.g., `=A1+B2*C3`)
- **Multiple Data Types** - Numbers, strings, and undefined values
- **Cell References** - Both absolute (`$A$1`) and relative (`A1`) references
- **Copy with Reference Adjustment** - Relative references update automatically when copying

### Supported Operations
| Operator | Description | Example |
|----------|-------------|---------|
| `+` | Addition / String concatenation | `=A1+B1` |
| `-` | Subtraction | `=A1-B1` |
| `*` | Multiplication | `=A1*B1` |
| `/` | Division | `=A1/B1` |
| `^` | Exponentiation | `=A1^2` |
| `-` (unary) | Negation | `=-A1` |
| `=`, `<>` | Equality / Inequality | `=A1=B1` |
| `<`, `<=`, `>`, `>=` | Comparison | `=A1>B1` |

### Built-in Functions
| Function | Description | Example |
|----------|-------------|---------|
| `SUM(range)` | Sum of numeric values in range | `=SUM(A1:A10)` |
| `COUNT(range)` | Count of defined cells | `=COUNT(A1:A10)` |
| `MIN(range)` | Minimum numeric value | `=MIN(A1:A10)` |
| `MAX(range)` | Maximum numeric value | `=MAX(A1:A10)` |
| `COUNTVAL(value, range)` | Count cells matching value | `=COUNTVAL(5, A1:A10)` |
| `IF(cond, true, false)` | Conditional evaluation | `=IF(A1>0, "positive", "negative")` |

### Advanced Features
- **Cyclic Dependency Detection** - Prevents infinite loops in cell references
- **File I/O with Integrity Check** - Save/load with checksum validation
- **Optimized Evaluation** - AST-based computation avoids re-parsing

### Class Overview

| Class | Purpose |
|-------|---------|
| `CSpreadsheet` | Main spreadsheet container and API |
| `CPos` | Cell position identifier (e.g., "A1", "B$2") |
| `Expr` | Abstract base class for all expressions |
| `Literal` | Numeric or string constant values |
| `CellReference` | Reference to another cell |
| `CellRange` | Range of cells (e.g., A1:B5) |
| `Addition`, `Subtraction`, etc. | Binary arithmetic operations |
| `CompareOp` | Comparison operations |
| `Function` | Base class for spreadsheet functions |
| `CCustomExprBuilder` | Builds AST from parsed expressions |

## 🚀 Usage

### Basic Example

```cpp
#include "main.cpp"

int main() {
    CSpreadsheet sheet;
    
    // Set numeric values
    sheet.setCell(CPos("A1"), "10");
    sheet.setCell(CPos("A2"), "20");
    
    // Set formula
    sheet.setCell(CPos("A3"), "=A1+A2");
    
    // Get computed value
    CValue result = sheet.getValue(CPos("A3"));  // Returns 30.0
    
    // Copy cells with reference adjustment
    sheet.copyRect(CPos("B1"), CPos("A1"), 1, 3);
    
    // Save to file
    std::ostringstream oss;
    sheet.save(oss);
    
    return 0;
}
```

### Cell Reference Types

```cpp
// Relative reference - adjusts when copied
sheet.setCell(CPos("A1"), "=B1+C1");

// Absolute column - column stays fixed when copied
sheet.setCell(CPos("A2"), "=$B1+C1");

// Absolute row - row stays fixed when copied
sheet.setCell(CPos("A3"), "=B$1+C1");

// Fully absolute - never changes when copied
sheet.setCell(CPos("A4"), "=$B$1+C1");
```

## 📊 Capabilities

The implementation supports the following feature flags:

| Feature | Status |
|---------|--------|
| `SPREADSHEET_CYCLIC_DEPS` | ✅ Enabled |
| `SPREADSHEET_FUNCTIONS` | ✅ Enabled |
| `SPREADSHEET_FILE_IO` | ✅ Enabled |
| `SPREADSHEET_SPEED` | ✅ Enabled |
| `SPREADSHEET_PARSER` | ❌ Uses provided parser