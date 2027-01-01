#pragma once

/// @file OperatorText.hpp
/// @brief How each operator is written.
///
/// @author kevin-mcm
/// @date 2027-01-01

#include "ast/Expr.hpp"

#include <string_view>

namespace cppi::sema {

/// The operators of the AST as they are written in a program, for messages and for the names of
/// the functions that overload them (`operator+`).
class OperatorText {
public:
    /// `+`, `<<`...
    [[nodiscard]] static constexpr std::string_view of(ast::BinaryOp op) {
        using ast::BinaryOp;
        switch (op) {
            case BinaryOp::Add: return "+";
            case BinaryOp::Sub: return "-";
            case BinaryOp::Mul: return "*";
            case BinaryOp::Div: return "/";
            case BinaryOp::Mod: return "%";
            case BinaryOp::Shl: return "<<";
            case BinaryOp::Shr: return ">>";
            case BinaryOp::BitAnd: return "&";
            case BinaryOp::BitOr: return "|";
            case BinaryOp::BitXor: return "^";
            case BinaryOp::LogicalAnd: return "&&";
            case BinaryOp::LogicalOr: return "||";
            case BinaryOp::Eq: return "==";
            case BinaryOp::Ne: return "!=";
            case BinaryOp::Lt: return "<";
            case BinaryOp::Gt: return ">";
            case BinaryOp::Le: return "<=";
            case BinaryOp::Ge: return ">=";
            case BinaryOp::Comma: return ",";
            case BinaryOp::ThreeWay: return "<=>";
        }
        return "?";
    }
    /// `-`, `!`...
    [[nodiscard]] static constexpr std::string_view of(ast::UnaryOp op) {
        switch (op) {
            case ast::UnaryOp::Plus: return "+";
            case ast::UnaryOp::Minus: return "-";
            case ast::UnaryOp::Not: return "!";
            case ast::UnaryOp::BitNot: return "~";
            case ast::UnaryOp::AddressOf: return "&";
            case ast::UnaryOp::Deref: return "*";
        }
        return "?";
    }
};

}  // namespace cppi::sema
