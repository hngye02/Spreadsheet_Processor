/*
 * expression.h
 * -- Builder and parser integration for converting tokenized expressions
 * into the expression tree represented by CExpr nodes.
 *
 * CExprBuilder is an abstract interface used by the parser to call back and
 * build expression nodes in the correct order using a stack-based approach.
 */
#pragma once
#include <string>
#include <stack>
#include "CExpr.h"

// Parser callback builder interface. The parser emits calls like opAdd(),
// valNumber(), valReference(), etc., and the implementation (CCustomExprBuilder)
// constructs the expression tree accordingly.
class CExprBuilder {
public:
    virtual void opAdd() = 0;

    virtual void opSub() = 0;

    virtual void opMul() = 0;

    virtual void opDiv() = 0;

    virtual void opPow() = 0;

    virtual void opNeg() = 0;

    virtual void opEq() = 0;

    virtual void opNe() = 0;

    virtual void opLt() = 0;

    virtual void opLe() = 0;

    virtual void opGt() = 0;

    virtual void opGe() = 0;

    virtual void valNumber(double val) = 0;

    virtual void valString(std::string val) = 0;

    virtual void valReference(std::string val) = 0;

    virtual void valRange(std::string val) = 0;

    virtual void funcCall(std::string fnName, int paramCount) = 0;
};
void parseExpression(std::string expr, CExprBuilder &builder);

class CCustomExprBuilder : public CExprBuilder {
public:    
    // Push a numeric literal
    void valNumber(double val) override {
        Literal lit(val);
        m_expressions.emplace(std::make_shared<Literal>(lit));
    }
    // Push a text literal
    void valString(std::string val) override {
        Literal lit(val);
        m_expressions.emplace(std::make_shared<Literal>(lit));
    }
    // Push a cell reference node. Handles $ markers for absolute references.
    void valReference(std::string val) override {
        bool abs_col = false;
        bool abs_row = false;

        auto split = CPos::splitPosition(val);
        if(split.first[0] == '$') {
            abs_col = true;
            split.first.erase(0, 1);
        }
        if(split.first[split.first.size() - 1] == '$') {
            abs_row = true;
            split.first.erase(split.first.size() - 1, 1);
        }
        CPos pos(split.first + split.second);
        CellReference cell(pos);
        cell.m_absolute_col = abs_col;
        cell.m_absolute_row = abs_row;

        m_expressions.emplace(std::make_shared<CellReference>(cell));
    }
    
    // Pop two values from the stack and create an Addition node
    void opAdd() override {
        CExpr rhs = m_expressions.top();
        m_expressions.pop();
        CExpr lhs = m_expressions.top();
        m_expressions.pop();

        m_expressions.emplace(std::make_shared<Addition>(lhs, rhs));
    }
    // Pop two values from the stack and create a Subtraction node
    void opSub() override {
        CExpr rhs = m_expressions.top();
        m_expressions.pop();
        CExpr lhs = m_expressions.top();
        m_expressions.pop();

        m_expressions.emplace(std::make_shared<Subtraction>(lhs, rhs));
    }
    // Pop two values from the stack and create a Multiplication node
    void opMul() override {
        CExpr rhs = m_expressions.top();
        m_expressions.pop();
        CExpr lhs = m_expressions.top();
        m_expressions.pop();

        m_expressions.emplace(std::make_shared<Multiplication>(lhs, rhs));
    }
    // Pop two values from the stack and create a Division node
    void opDiv() override {
        CExpr rhs = m_expressions.top();
        m_expressions.pop();
        CExpr lhs = m_expressions.top();
        m_expressions.pop();

        m_expressions.emplace(std::make_shared<Division>(lhs, rhs));
    }
    // Pop two values from the stack and create a Power node
    void opPow() override {
        CExpr rhs = m_expressions.top();
        m_expressions.pop();
        CExpr lhs = m_expressions.top();
        m_expressions.pop();

        m_expressions.emplace(std::make_shared<Power>(lhs, rhs));
    }

    // Create a negation node (unary)
    void opNeg() override {
        CExpr expr = m_expressions.top();
        m_expressions.pop();

        m_expressions.emplace(std::make_shared<SignChange>(expr));
    }
    // Create an equality comparison
    void opEq() override {
        CExpr rhs = m_expressions.top();
        m_expressions.pop();
        CExpr lhs = m_expressions.top();
        m_expressions.pop();

        m_expressions.emplace(std::make_shared<CompareOp>(lhs, rhs, ECompareType::EQUAL));
    }
    // Not-equal comparison
    void opNe() override {
        CExpr rhs = m_expressions.top();
        m_expressions.pop();
        CExpr lhs = m_expressions.top();
        m_expressions.pop();

        m_expressions.emplace(std::make_shared<CompareOp>(lhs, rhs, ECompareType::NOTEQUAL));
    }
    // Less-than comparison
    void opLt() override {
        CExpr rhs = m_expressions.top();
        m_expressions.pop();
        CExpr lhs = m_expressions.top();
        m_expressions.pop();

        m_expressions.emplace(std::make_shared<CompareOp>(lhs, rhs, ECompareType::LESS));
    }
    // Less-or-equal comparison
    void opLe() override {
        CExpr rhs = m_expressions.top();
        m_expressions.pop();
        CExpr lhs = m_expressions.top();
        m_expressions.pop();

        m_expressions.emplace(std::make_shared<CompareOp>(lhs, rhs, ECompareType::LESSEQUAL));
    }
    // Greater-than comparison
    void opGt() override {
        CExpr rhs = m_expressions.top();
        m_expressions.pop();
        CExpr lhs = m_expressions.top();
        m_expressions.pop();

        m_expressions.emplace(std::make_shared<CompareOp>(lhs, rhs, ECompareType::GREATER));
    }
    // Greater-or-equal comparison
    void opGe() override {
        CExpr rhs = m_expressions.top();
        m_expressions.pop();
        CExpr lhs = m_expressions.top();
        m_expressions.pop();

        m_expressions.emplace(std::make_shared<CompareOp>(lhs, rhs, ECompareType::GREATEREQUAL));
    }

    // Convert a string like "A1:B3" into a CellRange object and push to builder
    void valRange(std::string val) override {
        size_t colonPos = val.find(':');

        std::string startPosStr = val.substr(0, colonPos);
        std::string endPosStr = val.substr(colonPos + 1);

        bool abs_start_col = false;
        bool abs_start_row = false;
        auto split = CPos::splitPosition(startPosStr);
        if(split.first[0] == '$') {
            abs_start_col = true;
            split.first.erase(0, 1);
        }
        if(split.first[split.first.size() - 1] == '$') {
            abs_start_row = true;
            split.first.erase(split.first.size() - 1, 1);
        }

        bool abs_end_col = false;
        bool abs_end_row = false;
        split = CPos::splitPosition(endPosStr);
        if(split.first[0] == '$') {
            abs_end_col = true;
            split.first.erase(0, 1);
        }
        if(split.first[split.first.size() - 1] == '$') {
            abs_end_row = true;
            split.first.erase(split.first.size() - 1, 1);
        }

        CPos startPos(startPosStr);
        CPos endPos(endPosStr);
        auto range = std::make_shared<CellRange>(startPos, endPos);
        range->m_abs_start_col = abs_start_col;
        range->m_abs_start_row = abs_start_row;
        range->m_abs_end_col = abs_end_col;
        range->m_abs_end_row = abs_end_row;

        m_range = range;
    }

    void sum() {
        m_expressions.emplace(std::make_shared<Sum>(m_range, EFunctionType::SUM));
    }

    void count() {
        m_expressions.emplace(std::make_shared<Count>(m_range, EFunctionType::COUNT));
    }

    void min() {
        m_expressions.emplace(std::make_shared<Min>(m_range, EFunctionType::MIN));
    }

    void max() {
        m_expressions.emplace(std::make_shared<Max>(m_range, EFunctionType::MAX));
    }

    void countVal() {
        auto val = m_expressions.top();
        m_expressions.pop();
        m_expressions.emplace(std::make_shared<CountVal>(val,m_range, EFunctionType::COUNTVAL));
    }

    void ifFunction() {
        auto ifFalse = m_expressions.top();
        m_expressions.pop();
        auto ifTrue = m_expressions.top();
        m_expressions.pop();
        auto cond = m_expressions.top();
        m_expressions.pop();

        m_expressions.emplace(std::make_shared<If>(cond, ifTrue, ifFalse));
    }

    // Map function names to builder routines. The parser will call this
    // function with a name and the number of parameters. Builder decides how
    // to construct the corresponding function node.
    void funcCall(std::string fnName, int paramCount) override {
        if(fnName == "sum") {
            sum();
        }
        else if (fnName == "count") {
            count();
        }
        else if(fnName == "min") {
            min();
        }
        else if(fnName == "max") {
            max();
        }
        else if(fnName == "countval") {
            countVal();
        }
        else if(fnName == "if") {
            ifFunction();
        }
    }

    bool serialize(std::ostream& oss) const {
        try {
            int checksum = 0;
            size_t index = 1;
        for (const auto& pair : m_cells) {
                std::ostringstream expr_string;
                expr_string << *pair.second;
                std::string data = CPos::convertSizeTToColumn(pair.first.column()) + std::to_string(pair.first.row()) + ",=" + expr_string.str();
                for (char c : data) {
                    checksum ^= c * index;
                }
                oss << data;
                oss << "|";
                index++;
            }
            oss << checksum;
        }
        catch(...) {
            return false;
        }

        return true;
    }

    bool deserialize(std::istream& iss) {
        std::string line;
        int checksum = 0;
        size_t index = 1;
        while (std::getline(iss, line, '|')) {
            size_t comma = line.find(',');
            if (comma == std::string::npos) {
                break;
            }

            std::string pos = line.substr(0, comma);
            std::string expr = line.substr(comma + 1);

            for (char c : line) {
                checksum ^= c * index;
            }
            index++;
            CPos cPos(pos);
            try {
                parseExpression(expr, *this);
            }
            catch (...){
                while (!m_expressions.empty()) {
                    m_expressions.pop();
                }
                parseExpression(expr.substr(1), *this);
            }
            m_cells[cPos] = m_expressions.top();
            m_expressions.pop();
        }
        if(line != std::to_string(checksum)) {
            return false;
        }
        return true;
    }

    std::map<CPos,CExpr> m_cells;
    std::stack<CExpr> m_expressions;
    std::shared_ptr<CellRange> m_range;
};