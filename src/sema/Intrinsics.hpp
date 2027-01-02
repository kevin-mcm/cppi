#pragma once

/// @file Intrinsics.hpp
/// @brief Native operations the standard library prelude is built on.
///
/// Their names start with `__cppi_`, which player code cannot declare.
///
/// @author kevin-mcm <kevincardenasmiranda9@gmail.com>
/// @date 2026-10-08

#include "sema/TypeTable.hpp"

#include <cstdint>
#include <optional>
#include <string_view>
#include <vector>

namespace cppi::sema {

/// Native operations the prelude calls by their reserved names.
enum class Intrinsic : std::uint8_t {
    WriteLong,          ///< void __cppi_write_long(long)
    WriteDouble,        ///< void __cppi_write_double(double)
    WriteChar,          ///< void __cppi_write_char(char)
    WriteString,        ///< void __cppi_write_string(const char*)
    CheckIndex,         ///< void __cppi_check_index(long index, long size): out-of-bounds if outside
    BadAccess,          ///< void __cppi_bad_access(bool ok): reading an empty std::optional when !ok
    WriteULong,         ///< void __cppi_write_ulong(unsigned long)
    BadExpectedAccess,  ///< void __cppi_bad_expected_access(bool ok): reading the value of a std::expected holding an
                        ///< error
    Caught,             ///< pointer to the exception being handled (typed by the catch clause)
    Assert,             ///< void __cppi_assert(bool ok, const char* condition): what `assert` becomes
    // Threads and time (see vm/VmThreads.cpp). Times are nanoseconds.
    ThreadStart,      ///< long __cppi_thread_start(entry, task): runs entry(task) in a new thread; 0 if it cannot
    ThreadJoin,       ///< void __cppi_thread_join(long id): waits until the thread ends
    ThreadDetach,     ///< void __cppi_thread_detach(long id): nobody will join the thread
    ThreadId,         ///< long __cppi_thread_id(): the running thread; main is 1
    ThreadNotJoined,  ///< void __cppi_thread_not_joined(): stops a std::thread from being destroyed in use
    Sleep,            ///< void __cppi_sleep(long time)
    Yield,            ///< void __cppi_yield()
    Now,              ///< long __cppi_now(): since the program started
    Lock,             ///< bool __cppi_lock(long* state, int mode, long limit): see Scheduler::lock()
    Unlock,           ///< void __cppi_unlock(long* state, int mode)
    Wait,             ///< bool __cppi_wait(long* condition, long limit): false if the time ran out
    Notify,           ///< void __cppi_notify(long* condition, bool all)
    AtomicBegin,      ///< void __cppi_atomic_begin(long* object, int operation, int order): what follows is atomic
    AtomicEnd,        ///< void __cppi_atomic_end()
    CountAdd,         ///< int __cppi_count_add(int* count, int change): changes a count at once and returns it
    CountJoin,        ///< bool __cppi_count_join(int* count): adds 1 to a count, unless it is 0: then, false
    // Texts and numbers.
    WriteChars,    ///< void __cppi_write_chars(const char* text, int length)
    CopyChars,     ///< void __cppi_copy_chars(char* to, const char* from, int count): as std::memmove
    FormatDouble,  ///< int __cppi_format_double(char* out, double value, int precision, char style): as printf's
                   ///< "%.*f" (or 'e', 'g'...), at most 400 letters; it returns how many
    ParseDouble,   ///< double __cppi_parse_double(const char* text, int length): the text is a number without a sign
    Math,          ///< double __cppi_math(int function, double x, double y): see MathFunctions
    Address,       ///< unsigned long __cppi_address(const void* object): a number for each object
    Count,         ///< number of intrinsics
};

/// Signatures of the intrinsics.
class Intrinsics {
public:
    /// The signature of one intrinsic.
    struct Info {
        /// Its reserved name.
        std::string_view name;
        /// Return type.
        TypeRef result = TypeTable::kVoid;
        /// Parameter types.
        std::vector<TypeRef> params;
    };

    /// Signature of an intrinsic; `types` builds the pointer types.
    [[nodiscard]] static Info info(Intrinsic which, TypeTable& types) {
        switch (which) {
            case Intrinsic::WriteLong: return {"__cppi_write_long", TypeTable::kVoid, {TypeTable::kLong}};
            case Intrinsic::WriteDouble: return {"__cppi_write_double", TypeTable::kVoid, {TypeTable::kDouble}};
            case Intrinsic::WriteChar: return {"__cppi_write_char", TypeTable::kVoid, {TypeTable::kChar}};
            case Intrinsic::WriteString:
                return {"__cppi_write_string", TypeTable::kVoid, {types.pointer_to(TypeTable::kChar, true)}};
            case Intrinsic::CheckIndex:
                return {"__cppi_check_index", TypeTable::kVoid, {TypeTable::kLong, TypeTable::kLong}};
            case Intrinsic::BadAccess: return {"__cppi_bad_access", TypeTable::kVoid, {TypeTable::kBool}};
            case Intrinsic::WriteULong: return {"__cppi_write_ulong", TypeTable::kVoid, {TypeTable::kULong}};
            case Intrinsic::BadExpectedAccess:
                return {"__cppi_bad_expected_access", TypeTable::kVoid, {TypeTable::kBool}};
            case Intrinsic::Caught: return {"__cppi_caught", TypeTable::kVoid, {}};
            case Intrinsic::Assert:
                return {
                    "__cppi_assert", TypeTable::kVoid, {TypeTable::kBool, types.pointer_to(TypeTable::kChar, true)}};
            case Intrinsic::ThreadStart:  // ExpressionBinder::start_thread() checks its arguments
                return {"__cppi_thread_start", TypeTable::kLong, {}};
            case Intrinsic::ThreadJoin: return {"__cppi_thread_join", TypeTable::kVoid, {TypeTable::kLong}};
            case Intrinsic::ThreadDetach: return {"__cppi_thread_detach", TypeTable::kVoid, {TypeTable::kLong}};
            case Intrinsic::ThreadId: return {"__cppi_thread_id", TypeTable::kLong, {}};
            case Intrinsic::ThreadNotJoined: return {"__cppi_thread_not_joined", TypeTable::kVoid, {}};
            case Intrinsic::Sleep: return {"__cppi_sleep", TypeTable::kVoid, {TypeTable::kLong}};
            case Intrinsic::Yield: return {"__cppi_yield", TypeTable::kVoid, {}};
            case Intrinsic::Now: return {"__cppi_now", TypeTable::kLong, {}};
            case Intrinsic::Lock:
                return {"__cppi_lock",
                        TypeTable::kBool,
                        {types.pointer_to(TypeTable::kLong), TypeTable::kInt, TypeTable::kLong}};
            case Intrinsic::Unlock:
                return {"__cppi_unlock", TypeTable::kVoid, {types.pointer_to(TypeTable::kLong), TypeTable::kInt}};
            case Intrinsic::Wait:
                return {"__cppi_wait", TypeTable::kBool, {types.pointer_to(TypeTable::kLong), TypeTable::kLong}};
            case Intrinsic::Notify:
                return {"__cppi_notify", TypeTable::kVoid, {types.pointer_to(TypeTable::kLong), TypeTable::kBool}};
            case Intrinsic::AtomicBegin:
                return {"__cppi_atomic_begin",
                        TypeTable::kVoid,
                        {types.pointer_to(TypeTable::kLong), TypeTable::kInt, TypeTable::kInt}};
            case Intrinsic::AtomicEnd: return {"__cppi_atomic_end", TypeTable::kVoid, {}};
            case Intrinsic::CountAdd:
                return {"__cppi_count_add", TypeTable::kInt, {types.pointer_to(TypeTable::kInt), TypeTable::kInt}};
            case Intrinsic::CountJoin:
                return {"__cppi_count_join", TypeTable::kBool, {types.pointer_to(TypeTable::kInt)}};
            case Intrinsic::WriteChars:
                return {"__cppi_write_chars",
                        TypeTable::kVoid,
                        {types.pointer_to(TypeTable::kChar, true), TypeTable::kInt}};
            case Intrinsic::CopyChars:
                return {
                    "__cppi_copy_chars",
                    TypeTable::kVoid,
                    {types.pointer_to(TypeTable::kChar), types.pointer_to(TypeTable::kChar, true), TypeTable::kInt}};
            case Intrinsic::FormatDouble:
                return {"__cppi_format_double",
                        TypeTable::kInt,
                        {types.pointer_to(TypeTable::kChar), TypeTable::kDouble, TypeTable::kInt, TypeTable::kChar}};
            case Intrinsic::ParseDouble:
                return {"__cppi_parse_double",
                        TypeTable::kDouble,
                        {types.pointer_to(TypeTable::kChar, true), TypeTable::kInt}};
            case Intrinsic::Math:
                return {"__cppi_math", TypeTable::kDouble, {TypeTable::kInt, TypeTable::kDouble, TypeTable::kDouble}};
            case Intrinsic::Address:
                return {"__cppi_address", TypeTable::kULong, {types.pointer_to(TypeTable::kVoid, true)}};
            case Intrinsic::Count: break;
        }
        return {};
    }
};

}  // namespace cppi::sema
