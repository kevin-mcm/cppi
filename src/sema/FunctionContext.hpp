#pragma once

/// @file FunctionContext.hpp
/// @brief What the analyzer knows about the function whose body it is binding.
///
/// @author kevin-mcm <kevincardenasmiranda9@gmail.com>
/// @date 2026-10-08

#include "sema/FrameAllocator.hpp"
#include "sema/TypeInfo.hpp"
#include "sema/TypeTable.hpp"

#include <cstdint>
#include <map>
#include <optional>
#include <vector>

namespace cppi::ast {

struct LambdaExpr;

}  // namespace cppi::ast

namespace cppi::sema {

/// Forward declaration (see BoundTree.hpp).
struct BExpr;

/// The state of the function whose body is being bound.
struct FunctionContext {
    std::uint32_t function = 0;  ///< id in the function table (0 = the script)
    /// Declared (or deduced) return type.
    TypeRef return_type = TypeTable::kVoid;
    /// Its frame cells.
    FrameAllocator frame;
    std::uint32_t loop_depth = 0;         ///< `continue` is valid inside
    std::uint32_t breakable_depth = 0;    ///< `break` is valid inside (loops and switches)
    std::optional<std::uint32_t> record;  ///< member functions: `this` is the cell at offset 0
    /// A const member function: `*this` is const.
    bool const_this = false;
    bool has_this = true;                      ///< false in static member functions
    const BExpr* object = nullptr;             ///< a default member initializer: the object that `this` points to
    std::optional<std::uint32_t> result_slot;  ///< records returned through a hidden pointer
    bool deduced = false;                      ///< the first `return` decided the type: the others must have the same
    bool undeduced = false;                    ///< that `return` has a mistake: nobody knows the type
    bool deduce_return = false;                ///< lambdas without `-> T`: the first return decides
    bool trial = false;                        ///< bound during a trial: what it uses waits (see PendingBodies)

    /// Temporaries with destructors created by the expression being bound;
    /// the statement destroys them at the end of the full-expression.
    struct Temporary {
        /// Its first frame cell.
        std::uint32_t offset = 0;
        /// Its type.
        TypeRef type = 0;
        /// It only exists if all of these flags of the frame are set: see OptionalPart. Each one is inside
        /// the next one, and only means something if that one is set.
        std::vector<std::uint32_t> flags;
    };
    /// Pending temporaries of the current full-expression.
    std::vector<Temporary> temporaries;
    /// The first frame cells of those that were destroyed at the end of theirs: see BRelease.
    std::vector<std::uint32_t> released;

    /// The arguments being bound are only for deducing a class (`Guard g([] { ... });`): they are bound again later.
    bool deducing = false;
    /// The classes of their lambdas, which have to be the same then.
    std::map<const ast::LambdaExpr*, TypeRef> deduced_lambdas;
};

}  // namespace cppi::sema
