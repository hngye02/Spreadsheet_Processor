#include <cassert>
#include <iostream>
#include <memory>
#include <sstream>
#include <string>
#include <stack>
#include <cmath>
#include "CPos.h"

// Value type used by expressions
// variants: monostate = empty / error, double = numeric value, string = text
using CValue = std::variant<std::monostate, double, std::string>;

// Abstract base class for all expression nodes
// - print: string representation
// - eval: evaluate the expression and return a CValue (double/string/monostate)
// - moveCell: shift any cell references by a vertical/horizontal offset
// - clone: deep copy of the expression node
class Expr {
public:
    virtual ~Expr() = default;

    virtual void print(std::ostream &os) const = 0;

    virtual CValue eval(std::shared_ptr<std::map<CPos, std::shared_ptr<Expr>>> expressions, std::unordered_set<CPos, CPosHash>& inProgress) const = 0;

    virtual void moveCell(int vertical, int horizontal) = 0;

    virtual std::shared_ptr<Expr> clone() const = 0;

    friend std::ostream &operator<<(std::ostream &os, const Expr &expr) {
        expr.print(os);
        return os;
    }
};

using CExpr = std::shared_ptr<Expr>;

// This header defines the expression node types used by the spreadsheet
// evaluator: literals, binary operators (+,-,*,/,^), comparisons, and
// functions/aggregates over ranges. Expressions can be printed, cloned
// and evaluated to produce CValue (double/string/monostate).


class Literal : public Expr {
public:
    Literal(double value) : m_value(value) {}
    Literal(std::string value) : m_value(value) {}
    Literal() : m_value(std::monostate()) {}

    Literal(const Literal& other) :  m_value(other.m_value) {}

    Literal& operator=(const Literal& other) {
        if(this == &other) {
            return *this;
        }
        m_value = other.m_value;
        return *this;
    }

    CExpr clone() const override {
        return std::make_shared<Literal>(*this);
    }

    void print(std::ostream &os) const override {
        std::visit([&os](auto&& arg) {
            using T = std::decay_t<decltype(arg)>;
            if constexpr (std::is_same_v<T, std::monostate>)
                os << "monostate";
            else
                os << arg;
        }, m_value);
    }

    // A Literal just returns its stored value
    CValue eval(std::shared_ptr<std::map<CPos, CExpr>> expressions, std::unordered_set<CPos, CPosHash>& inProgress) const override {
        return m_value;
    }

    void moveCell(int vertical, int horizontal) override {
        return;
    }

private:
    CValue m_value;
};

class Addition : public Expr {
public:
    Addition(CExpr lhs, CExpr rhs) : Expr(), m_lhs(std::move(lhs)), m_rhs(std::move(rhs)) {}

    ~Addition() override = default;

    Addition(const Addition& other) :  m_lhs(other.m_lhs->clone()), m_rhs(other.m_rhs->clone()) {}

    Addition& operator=(const Addition& other) {
        if(this == &other) {
            return *this;
        }
        Addition tmp(other);
        std::swap(this->m_rhs, tmp.m_rhs);
        std::swap(this->m_lhs, tmp.m_lhs);
        return *this;
    }

    CExpr clone() const override {
        Addition tmp(*this);
        return std::make_shared<Addition>(tmp);
    }

    void print(std::ostream &os) const override {
        os << "(";
        m_lhs->print(os);
        os << " + ";
        m_rhs->print(os);
        os << ")";
    }

    // Evaluate both sides and perform add/concatenation depending on types
    CValue eval(std::shared_ptr<std::map<CPos, CExpr>> expressions, std::unordered_set<CPos, CPosHash>& inProgress) const override {
        auto lhs = m_lhs->eval(expressions, inProgress);
        auto rhs = m_rhs->eval(expressions, inProgress);

        if(std::holds_alternative<std::monostate>(lhs) || std::holds_alternative<std::monostate>(rhs)) {
            return std::monostate();
        }
        else if(std::holds_alternative<double>(lhs) && std::holds_alternative<double>(rhs)) {
            return std::get<double>(lhs) + std::get<double>(rhs);
        }
        else if(std::holds_alternative<std::string>(lhs) && std::holds_alternative<double>(rhs)) {
            return std::get<std::string>(lhs) + std::to_string(std::get<double>(rhs));
        }
        else if(std::holds_alternative<double>(lhs) && std::holds_alternative<std::string>(rhs)) {
            return std::to_string(std::get<double>(lhs)) + std::get<std::string>(rhs);
        }
        else {
            return std::get<std::string>(lhs) + std::get<std::string>(rhs);
        }
    }

    void moveCell(int vertical, int horizontal) override {
        m_lhs->moveCell(vertical, horizontal);
        m_rhs->moveCell(vertical, horizontal);
    }
private:
    CExpr m_lhs;
    CExpr m_rhs;
};

class Multiplication : public Expr {
public:
    Multiplication(CExpr lhs, CExpr rhs) : m_lhs(std::move(lhs)), m_rhs(std::move(rhs)) {}

    ~Multiplication() override = default;

    Multiplication(const Multiplication& other) :  m_lhs(other.m_lhs->clone()), m_rhs(other.m_rhs->clone()) {}

    Multiplication& operator=(const Multiplication& other) {
        if(this == &other) {
            return *this;
        }
        Multiplication tmp(other);
        std::swap(this->m_rhs, tmp.m_rhs);
        std::swap(this->m_lhs, tmp.m_lhs);
        return *this;
    }

    CExpr clone() const override {
        return std::make_shared<Multiplication>(*this);
    }

    void print(std::ostream &os) const override {
        os << "(";
        m_lhs->print(os);
        os << " * ";
        m_rhs->print(os);
        os << ")";
    }

    // Multiplication only succeeds for numeric values; otherwise returns monostate
    CValue eval(std::shared_ptr<std::map<CPos, CExpr>> expressions, std::unordered_set<CPos, CPosHash>& inProgress) const override {
        try {
            auto lhs = std::get<double>(m_lhs->eval(expressions, inProgress));
            auto rhs = std::get<double>(m_rhs->eval(expressions, inProgress));

            return lhs * rhs;
        }
        catch (...) {
            return CValue();
        }
    }

    void moveCell(int vertical, int horizontal) override {
        m_lhs->moveCell(vertical, horizontal);
        m_rhs->moveCell(vertical, horizontal);
    }
private:
    CExpr m_lhs;
    CExpr m_rhs;
};

class Power : public Expr {
public:
    Power(CExpr lhs, CExpr rhs) : m_lhs(std::move(lhs)), m_rhs(std::move(rhs)) {}

    ~Power() override = default;

    Power(const Power& other) :  m_lhs(other.m_lhs->clone()), m_rhs(other.m_rhs->clone()) {}

    Power& operator=(const Power& other) {
        if(this == &other) {
            return *this;
        }
        Power tmp(other);
        std::swap(this->m_rhs, tmp.m_rhs);
        std::swap(this->m_lhs, tmp.m_lhs);
        return *this;
    }
    CExpr clone() const override {
        return std::make_shared<Power>(*this);
    }
    void print(std::ostream &os) const override {
        os << "(";
        m_lhs->print(os);
        os << "^";
        m_rhs->print(os);
        os << ")";
    }

    // Power: lhs^rhs (numeric only)
    CValue eval(std::shared_ptr<std::map<CPos, CExpr>> expressions, std::unordered_set<CPos, CPosHash>& inProgress) const override {
        try {
            auto lhs = std::get<double>(m_lhs->eval(expressions, inProgress));
            auto rhs = std::get<double>(m_rhs->eval(expressions, inProgress));

            return std::pow(lhs, rhs);
        }
        catch (...) {
            return CValue();
        }
    }
    void moveCell(int vertical, int horizontal) override {
        m_lhs->moveCell(vertical, horizontal);
        m_rhs->moveCell(vertical, horizontal);
    }
private:
    CExpr m_lhs;
    CExpr m_rhs;
};

class Division : public Expr {
public:
    Division(CExpr lhs, CExpr rhs) : m_lhs(std::move(lhs)), m_rhs(std::move(rhs)) {}

    ~Division() override = default;

    Division(const Division& other) :  m_lhs(other.m_lhs->clone()), m_rhs(other.m_rhs->clone()) {}

    Division& operator=(const Division& other) {
        if(this == &other) {
            return *this;
        }
        Division tmp(other);
        std::swap(this->m_rhs, tmp.m_rhs);
        std::swap(this->m_lhs, tmp.m_lhs);
        return *this;
    }
    CExpr clone() const override {
        return std::make_shared<Division>(*this);
    }
    void print(std::ostream &os) const override {
        os << "(";
        m_lhs->print(os);
        os << " / ";
        m_rhs->print(os);
        os << ")";
    }

    // Division: numeric division with divide-by-zero check
    CValue eval(std::shared_ptr<std::map<CPos, CExpr>> expressions, std::unordered_set<CPos, CPosHash>& inProgress) const override {
        try {
            auto lhs = std::get<double>(m_lhs->eval(expressions, inProgress));
            auto rhs = std::get<double>(m_rhs->eval(expressions, inProgress));

            if(rhs == 0) {
                return std::monostate();
            }

            return lhs / rhs;
        }
        catch (...) {
            return CValue();
        }
    }

    void moveCell(int vertical, int horizontal) override {
        m_lhs->moveCell(vertical, horizontal);
        m_rhs->moveCell(vertical, horizontal);
    }
private:
    CExpr m_lhs;
    CExpr m_rhs;
};

class Subtraction : public Expr {
public:
    Subtraction(CExpr lhs, CExpr rhs) : m_lhs(std::move(lhs)), m_rhs(std::move(rhs)) {}

    ~Subtraction() override = default;

    Subtraction(const Subtraction& other) :  m_lhs(other.m_lhs->clone()), m_rhs(other.m_rhs->clone()) {}

    Subtraction& operator=(const Subtraction& other) {
        if(this == &other) {
            return *this;
        }
        Subtraction tmp(other);
        std::swap(this->m_rhs, tmp.m_rhs);
        std::swap(this->m_lhs, tmp.m_lhs);
        return *this;
    }
    CExpr clone() const override {
        return std::make_shared<Subtraction>(*this);
    }
    void print(std::ostream &os) const override {
        os << "(";
        m_lhs->print(os);
        os << " - ";
        m_rhs->print(os);
        os << ")";
    }

    // Subtraction: numeric only
    CValue eval(std::shared_ptr<std::map<CPos, CExpr>> expressions, std::unordered_set<CPos, CPosHash>& inProgress) const override {
        try {
            auto lhs = std::get<double>(m_lhs->eval(expressions, inProgress));
            auto rhs = std::get<double>(m_rhs->eval(expressions, inProgress));

            return lhs - rhs;
        }
        catch (...) {
            return CValue();
        }
    }

    void moveCell(int vertical, int horizontal) override {
        m_lhs->moveCell(vertical, horizontal);
        m_rhs->moveCell(vertical, horizontal);
    }
private:
    CExpr m_lhs;
    CExpr m_rhs;
};

class SignChange : public Expr {
public:
    SignChange(CExpr expr) : m_expr(std::move(expr)) {}

    ~SignChange() override = default;

    SignChange(const SignChange& other) :  m_expr(other.m_expr->clone()) {}

    SignChange& operator=(const SignChange& other) {
        if(this == &other) {
            return *this;
        }
        SignChange tmp(other);
        std::swap(this->m_expr, tmp.m_expr);
        return *this;
    }
    CExpr clone() const override {
        return std::make_shared<SignChange>(*this);
    }
    void print(std::ostream &os) const override {
        os << "(";
        os << "-";
        m_expr->print(os);
        os << ")";
    }

    // Negates a numeric expression
    CValue eval(std::shared_ptr<std::map<CPos, CExpr>> expressions, std::unordered_set<CPos, CPosHash>& inProgress) const override {
        try {
            auto expr = std::get<double>(m_expr->eval(expressions, inProgress));

            return expr * -1;
        }
        catch (...) {
            return CValue();
        }
    }

    void moveCell(int vertical, int horizontal) override {
        m_expr->moveCell(vertical, horizontal);
    }
private:
    CExpr m_expr;
};

class If : public Expr {
public:
    If(const CExpr cond, const CExpr ifTrue, const CExpr ifFalse) : m_cond(std::move(cond)), m_true(std::move(ifTrue)), m_false(std::move(ifFalse)) {}

    If(const If& other) :  m_cond(other.m_cond->clone()), m_true(other.m_true->clone()), m_false(other.m_false->clone()) {}

    If& operator=(const If& other) {
        if(this == &other) {
            return *this;
        }
        If tmp(other);
        std::swap(this->m_cond, tmp.m_cond);
        std::swap(this->m_true, tmp.m_true);
        std::swap(this->m_false, tmp.m_false);
        return *this;
    }
    CExpr clone() const override {
        return std::make_shared<If>(*this);
    }
    void print(std::ostream &os) const override {
        os << "if(";
        m_cond->print(os);
        os << ",";
        m_true->print(os);
        os << ",";
        m_false->print(os);
        os << ")";
    }

    // Conditional expression: if(cond, trueExpr, falseExpr)
    // cond is considered false if it is 0; strings/monostate => monostate result
    CValue eval(std::shared_ptr<std::map<CPos, CExpr>> expressions, std::unordered_set<CPos, CPosHash>& inProgress) const override {
        auto ev = m_cond->eval(expressions, inProgress);

        if(std::holds_alternative<std::string>(ev) || std::holds_alternative<std::monostate>(ev)) {
            return std::monostate();
        }
        double value = std::get<double>(ev);
        if(value != 0.0) {
            return m_true->eval(expressions, inProgress);
        }
        else {
            return m_false->eval(expressions, inProgress);
        }
    }

    void moveCell(int vertical, int horizontal) override {
        m_cond->moveCell(vertical, horizontal);
        m_true->moveCell(vertical, horizontal);
        m_false->moveCell(vertical, horizontal);
    }
private:
    CExpr m_cond;
    CExpr m_true;
    CExpr m_false;
};

class CellReference : public Expr {
public:
    CellReference(const CPos& pos) : m_pos(std::make_shared<CPos>(pos)) {}

    ~CellReference() override = default;

    CellReference(const CellReference& other) : m_pos(std::make_shared<CPos>(other.m_pos->column(), other.m_pos->row())),
                                                m_absolute_col(other.m_absolute_col), m_absolute_row(other.m_absolute_row) {}

    CellReference& operator=(const CellReference& other) {
        if(this == &other) {
            return *this;
        }
        CellReference tmp(other);
        std::swap(this->m_pos, tmp.m_pos);
        return *this;
    }
    CExpr clone() const override {
        return std::make_shared<CellReference>(*this);
    }
    void print(std::ostream &os) const override {
        if(m_absolute_col) {
            os << "$";
        }
        os << CPos::convertSizeTToColumn(m_pos->column());
        if(m_absolute_row) {
            os << "$";
        }
        os << m_pos->row();
    }

    // Evaluate a referenced cell: detects cycles using `inProgress` and returns monostate on cycle or missing
    CValue eval(std::shared_ptr<std::map<CPos, CExpr>> expressions, std::unordered_set<CPos, CPosHash>& inProgress) const override {
        if (inProgress.find(*m_pos) != inProgress.end()) {
            return CValue();
        }

        inProgress.insert(*m_pos);

        if (expressions->find(*m_pos) == expressions->end()) {
            inProgress.erase(*m_pos);
            return CValue();
        }

        auto val = (*expressions)[*m_pos]->eval(expressions, inProgress);
        inProgress.erase(*m_pos);
        return val;
    }

    void moveCell(int vertical, int horizontal) override {
        if(m_absolute_col) {
            horizontal = 0;
        }
        if(m_absolute_row) {
            vertical = 0;
        }
        m_pos->move(vertical, horizontal);
    }

    std::shared_ptr<CPos> m_pos;
    bool m_absolute_col;
    bool m_absolute_row;
};

class CellRange : public Expr {
public:
    CellRange(const CPos& start, const CPos& end) : m_start(start), m_end(end) {}
    CellRange(const CellRange& other)
            : m_start(other.m_start),
              m_end(other.m_end),
              m_abs_start_col(other.m_abs_start_col),
              m_abs_start_row(other.m_abs_start_row),
              m_abs_end_col(other.m_abs_end_col),
              m_abs_end_row(other.m_abs_end_row) {}

    CellRange& operator=(const CellRange& other) {
        if(this == &other) {
            return *this;
        }

        CellRange tmp(other);
        std::swap(tmp.m_start, this->m_start);
        std::swap(tmp.m_end, this->m_end);

        this->m_abs_start_col = tmp.m_abs_start_col;
        this->m_abs_start_row = tmp.m_abs_start_row;
        this->m_abs_end_col = tmp.m_abs_end_col;
        this->m_abs_end_row = tmp.m_abs_end_row;

        return *this;
    }

    ~CellRange() override = default;

    void print(std::ostream &os) const override {
        os << "(";
        os << (m_abs_start_col ? "$" : "");
        os << CPos::convertSizeTToColumn(m_start.column());
        os << (m_abs_end_row ? "$" : "");
        os << m_start.row();
        os << ":";
        os << (m_abs_end_col ? "$" : "");
        os << CPos::convertSizeTToColumn(m_end.column());
        os << (m_abs_end_row ? "$" : "");
        os << m_end.row();
        os << ")";
    }

    // Ranges are primarily used in aggregate functions (COUNT, SUM, etc.)
    // The plain eval of a range returns monostate.
    CValue eval(std::shared_ptr<std::map<CPos, CExpr>> expressions, std::unordered_set<CPos, CPosHash>& inProgress) const override {
        return std::monostate();
    }

    void moveCell(int vertical, int horizontal) override {
        int verticalStart = vertical;
        int verticalEnd = vertical;
        int horizontalStart = horizontal;
        int horizontalEnd = horizontal;
        if(m_abs_start_col) {
            horizontalStart = 0;
        }
        if(m_abs_start_row) {
            verticalStart = 0;
        }
        if(m_abs_end_col) {
            horizontalEnd = 0;
        }
        if(m_abs_end_row) {
            verticalEnd = 0;
        }

        m_start.move(verticalStart, horizontalStart);
        m_end.move(verticalEnd, horizontalEnd);
    }

    CExpr clone() const override {
        return std::make_shared<CellRange>(*this);
    }

    CPos m_start;
    CPos m_end;
    bool m_abs_start_col;
    bool m_abs_start_row;
    bool m_abs_end_col;
    bool m_abs_end_row;
};
enum class EFunctionType {
    COUNT,
    COUNTVAL,
    SUM,
    MAX,
    MIN
};
class Function : public Expr {
public:
    // Base class for aggregate functions operating over a CellRange
    // Supported functions: count, countval, sum, max, min
    Function(const std::shared_ptr<CellRange> range, EFunctionType type) : m_type(type), m_range(range) {}
    Function(const Function& other) {
        this->m_type = other.m_type;
        this->m_range = other.m_range;
    }
    ~Function() override = default;

    void print(std::ostream &os) const override {
        switch (m_type) {
            case EFunctionType::COUNT: os << "count("; break;
            case EFunctionType::SUM: os << "sum("; break;
            case EFunctionType::MAX: os << "max("; break;
            case EFunctionType::MIN: os << "min("; break;
            default: break;
        }

        m_range->print(os);

        os << ")";
    }

    void moveCell(int vertical, int horizontal) override {
        m_range->moveCell(vertical, horizontal);
    }
    EFunctionType m_type;
    std::shared_ptr<CellRange> m_range;
};

class Count : public Function {
public:
    Count(const std::shared_ptr<CellRange> range, EFunctionType type) : Function(range, type) {}
    Count(const Count& other) : Function(other.m_range, other.m_type) {}
    Count& operator=(const Count& other) {
        if(this == &other) {
            return *this;
        }
        Count tmp(other);
        std::swap(tmp.m_range, this->m_range);
        this->m_type = tmp.m_type;
        return *this;
    }
    CValue eval(std::shared_ptr<std::map<CPos, CExpr>> expressions, std::unordered_set<CPos, CPosHash>& inProgress) const override {
        double count = 0;
        int horizontal = CPos::colDiff(m_range->m_end, m_range->m_start);
        int vertical = CPos::rowDiff(m_range->m_end, m_range->m_start);

        for(int i = 0; i <= horizontal; ++i) {
            for(int j = 0; j <= vertical ; ++j) {
                CPos pos(m_range->m_start.column() + i, m_range->m_start.row() + j);
                auto val = (*expressions)[pos]->eval(expressions, inProgress);
                if(!std::holds_alternative<std::monostate>(val)) {
                    count++;
                }
            }
        }
        return count;
    }

    CExpr clone() const override {
        return std::make_shared<Count>(*this);
    }
};

class CountVal : public Function {
public:
    CountVal(const CExpr val, const std::shared_ptr<CellRange> range, EFunctionType type) : Function(range, type), m_val(std::move(val)) {}
    CountVal(const CountVal& other) : Function(other.m_range, other.m_type), m_val(other.m_val->clone()) {}
    CountVal& operator=(const CountVal& other) {
        if(this == &other) {
            return *this;
        }
        CountVal tmp(other);
        std::swap(tmp.m_range, this->m_range);
        std::swap(tmp.m_val, this->m_val);
        this->m_type = other.m_type;
        return *this;
    }
    void print(std::ostream& os) const override {
        os << "countval(";
        m_val->print(os);
        os << ",";
        m_range->print(os);
        os << ")";
    }
    CValue eval(std::shared_ptr<std::map<CPos, CExpr>> expressions, std::unordered_set<CPos, CPosHash>& inProgress) const override {
        double count = 0;

        int horizontal = CPos::colDiff(m_range->m_end, m_range->m_start);
        int vertical = CPos::rowDiff(m_range->m_end, m_range->m_start);

        auto cond = m_val->eval(expressions, inProgress);
        if(std::holds_alternative<std::monostate>(cond)) {
            return count;

        }
        bool isDouble = std::holds_alternative<double>(cond);

        for(int i = 0; i <= horizontal; ++i) {
            for(int j = 0; j <= vertical ; ++j) {
                CPos pos(m_range->m_start.column() + i, m_range->m_start.row() + j);
                auto val = (*expressions)[pos]->eval(expressions, inProgress);

                if(std::holds_alternative<double>(val) && isDouble) {
                    if(std::get<double>(val) == std::get<double>(cond)) { count++;}
                }
                else if(std::holds_alternative<std::string>(val) && !isDouble) {
                    if(std::get<std::string>(val) == std::get<std::string>(cond)) { count++;}
                }
            }
        }
        return count;
    }
    CExpr clone() const override {
        return std::make_shared<CountVal>(*this);
    }
private:
    CExpr m_val;
};

class Sum : public Function {
public:
    Sum(const std::shared_ptr<CellRange> range, EFunctionType type) : Function(range, type) {}
    CValue eval(std::shared_ptr<std::map<CPos, CExpr>> expressions, std::unordered_set<CPos, CPosHash>& inProgress) const override {
        double sum = 0;
        int horizontal = CPos::colDiff(m_range->m_end, m_range->m_start);
        int vertical = CPos::rowDiff(m_range->m_end, m_range->m_start);

        for(int i = 0; i <= horizontal; ++i) {
            for(int j = 0; j <= vertical ; ++j) {
                CPos pos(m_range->m_start.column() + i, m_range->m_start.row() + j);
                auto val = (*expressions)[pos]->eval(expressions, inProgress);
                if(std::holds_alternative<double>(val)) {
                    sum += std::get<double>(val);
                }
            }
        }
        return sum;
    }
    Sum(const Sum& other) : Function(other.m_range, other.m_type) {}
    Sum& operator=(const Sum& other) {
        if(this == &other) {
            return *this;
        }
        Sum tmp(other);
        std::swap(tmp.m_range, this->m_range);
        this->m_type = other.m_type;
        return *this;
    }
    CExpr clone() const override {
        return std::make_shared<Sum>(*this);
    }
};

class Max : public Function {
public:
    Max(const std::shared_ptr<CellRange> range, EFunctionType type) : Function(range, type) {}
    Max(const Max& other) : Function(other.m_range, other.m_type) {}
    Max& operator=(const Max& other) {
        if(this == &other) {
            return *this;
        }
        Max tmp(other);
        std::swap(tmp.m_range, this->m_range);
        this->m_type = other.m_type;
        return *this;
    }
    CValue eval(std::shared_ptr<std::map<CPos, CExpr>> expressions, std::unordered_set<CPos, CPosHash>& inProgress) const override {
        bool valid = false;
        double max = std::numeric_limits<double>::lowest();

        int horizontal = CPos::colDiff(m_range->m_end, m_range->m_start);
        int vertical = CPos::rowDiff(m_range->m_end, m_range->m_start);

        for(int i = 0; i <= horizontal; ++i) {
            for(int j = 0; j <= vertical ; ++j) {
                CPos pos(m_range->m_start.column() + i, m_range->m_start.row() + j);
                auto val = (*expressions)[pos]->eval(expressions, inProgress);
                if(std::holds_alternative<double>(val) && std::get<double>(val) > max) {
                    max = std::get<double>(val);
                    valid = true;
                }
            }

        }
        if(!valid) {
            return std::monostate();
        }
        return max;
    }

    CExpr clone() const override {
        return std::make_shared<Max>(*this);
    }
};

class Min : public Function {
public:
    Min(const std::shared_ptr<CellRange> range, EFunctionType type) : Function(range, type) {}
    Min(const Min& other) : Function(other.m_range, other.m_type) {}
    Min& operator=(const Min& other) {
        if(this == &other) {
            return *this;
        }
        Min tmp(other);
        std::swap(tmp.m_range, this->m_range);
        this->m_type = other.m_type;
        return *this;
    }
    CValue eval(std::shared_ptr<std::map<CPos, CExpr>> expressions, std::unordered_set<CPos, CPosHash>& inProgress) const override {
        bool valid = false;
        double min = std::numeric_limits<double>::max();
        int horizontal = CPos::colDiff(m_range->m_end, m_range->m_start);
        int vertical = CPos::rowDiff(m_range->m_end, m_range->m_start);

        for(int i = 0; i <= horizontal; ++i) {
            for(int j = 0; j <= vertical ; ++j) {
                CPos pos(m_range->m_start.column() + i, m_range->m_start.row() + j);
                auto val = (*expressions)[pos]->eval(expressions, inProgress);
                if(std::holds_alternative<double>(val) && std::get<double>(val) < min) {
                    min = std::get<double>(val);
                    valid = true;
                }
            }

        }
        if(!valid) {
            return std::monostate();
        }
        return min;
    }
    CExpr clone() const override {
        return std::make_shared<Min>(*this);
    }
};

enum class ECompareType {
    GREATER,
    LESS,
    EQUAL,
    GREATEREQUAL,
    LESSEQUAL,
    NOTEQUAL
};

class CompareOp : public Expr {
public:
    // Comparison operation between two expressions (>, <, =, >=, <=, <>)
    CompareOp(const CExpr lhs, const CExpr rhs, const ECompareType type) : m_lhs(std::move(lhs)), m_rhs(std::move(rhs)), m_op(type) {}
    ~CompareOp() override = default;

    CompareOp(const CompareOp& other) : m_lhs(other.m_lhs->clone()), m_rhs(other.m_rhs->clone()), m_op(other.m_op) {}

    CompareOp& operator=(const CompareOp& other) {
        if(this == &other) {
            return *this;
        }
        CompareOp tmp(other);
        std::swap(this->m_lhs, tmp.m_lhs);
        std::swap(this->m_rhs, tmp.m_rhs);

        return *this;
    }
    CExpr clone() const override {
        return std::make_shared<CompareOp>(*this);
    }
    void print(std::ostream &os) const override {
        os << "(";
        m_lhs->print(os);
        switch (m_op) {
            case ECompareType::GREATER: os << ">"; break;
            case ECompareType::LESS: os << "<"; break;
            case ECompareType::EQUAL: os << "="; break;
            case ECompareType::GREATEREQUAL: os << ">="; break;
            case ECompareType::LESSEQUAL: os << "<="; break;
            case ECompareType::NOTEQUAL: os << "<>"; break;

            default: break;
        }
        m_rhs->print(os);
        os << ")";
    }

    CValue eval(std::shared_ptr<std::map<CPos, CExpr>> expressions, std::unordered_set<CPos, CPosHash>& inProgress) const override {
        auto lhs = m_lhs->eval(expressions, inProgress);
        auto rhs = m_rhs->eval(expressions, inProgress);
        if(std::holds_alternative<double>(lhs) && std::holds_alternative<double>(rhs)) {
            double lhs_val = std::get<double>(lhs);
            double rhs_val = std::get<double>(rhs);

            return compare(lhs_val, rhs_val);
        }
        else if (std::holds_alternative<std::string>(lhs) && std::holds_alternative<std::string>(rhs)) {
            std::string lhs_val = std::get<std::string>(lhs);
            std::string rhs_val = std::get<std::string>(rhs);

            return compare(lhs_val, rhs_val);
        }

        return std::monostate();
    }

    template<typename T>
    double compare(T lhs, T rhs) const {
        switch(m_op) {
            case ECompareType::GREATER:
                return lhs > rhs;
            case ECompareType::LESS:
                return lhs < rhs;
            case ECompareType::EQUAL:
                return lhs == rhs;
            case ECompareType::GREATEREQUAL:
                return lhs >= rhs;
            case ECompareType::LESSEQUAL:
                return lhs <= rhs;
            case ECompareType::NOTEQUAL:
                return lhs != rhs;
        }
        return 0;
    }

    void moveCell(int vertical, int horizontal) override {
        m_lhs->moveCell(vertical, horizontal);
        m_rhs->moveCell(vertical, horizontal);
    }

    CExpr m_lhs;
    CExpr m_rhs;
    ECompareType m_op;
};