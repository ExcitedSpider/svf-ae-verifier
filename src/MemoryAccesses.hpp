#pragma once

#include "Graphs/ICFG.h"
#include <optional>
#include <string>
#include <string_view>
#include <vector>
#include "Util/ExtAPI.h"

namespace SVF {

struct CallRule {
    std::optional<unsigned> destination;
    std::optional<unsigned> source;
    std::optional<unsigned> count;
    bool maximumOnly = false;
    bool sourceMaximum = false;
    bool wide = false;
};

inline std::optional<CallRule> memoryCall(const CallICFGNode& call)
{
    const auto* callee = call.getCalledFunction();
    if (!callee)
        return std::nullopt;
    const auto& name = callee->getName();
    // Bounded formatted output can stop before the supplied limit.
    if (name == "snprintf" || name == "vsnprintf")
        return CallRule{0, std::nullopt, 1, true};
    if (name == "swprintf" || name == "vswprintf")
        return CallRule{0, std::nullopt, 1, true, false, true};

    auto* ext = ExtAPI::getExtAPI();
    // The predicate reads the annotation map without inserting missing entries.
    const auto annotated = [ext, callee](const char* family) {
        return ext->hasExtFuncAnnotation(callee, family);
    };
    // Padding makes the write exact even if SVF classifies this as STRCPY.
    if (name == "wcsncpy")
        return CallRule{0, 1, 2, false, true, true};
    if (annotated("STRLEN"))
        return CallRule{std::nullopt, 0, std::nullopt};
    if (annotated("STRCPY") || annotated("STRCAT"))
        return CallRule{0, 1, std::nullopt};
    if (annotated("MEMSET"))
        return CallRule{0, std::nullopt, 2,
                        name == "__memset_chk", false, name == "wmemset"};
    if (!annotated("MEMCPY"))
        return std::nullopt;
    if (name == "bcopy")
        return CallRule{1, 0, 2};
    if (name == "memccpy")
        return CallRule{0, 1, 3, true};
    if (name == "iconv")
        return CallRule{3, 1, std::nullopt};
    return CallRule{0, 1, 2, name == "__memcpy_chk" || name == "__memmove_chk", name == "strncpy"};
}

struct MemoryAccess {
    const ICFGNode* node;
    const SVFStmt* stmt;
    std::string_view kind;
    std::optional<CallRule> rule;
    std::string callee;
};

inline std::vector<MemoryAccess> memoryAccesses(const ICFG& icfg)
{
    std::vector<MemoryAccess> result;
    for (const auto& [id, node] : icfg)
    {
        if (const auto* call = SVFUtil::dyn_cast<CallICFGNode>(node))
        {
            if (const auto rule = memoryCall(*call))
            {
                const auto& callee = call->getCalledFunction()->getName();
                if (rule->destination)
                    result.push_back({node, nullptr, "call-write", rule, callee});
                if (rule->source)
                    result.push_back({node, nullptr, "call-read", rule, callee});
            }
            continue;
        }
        // Synthetic call and return effects are not individual access sites.
        if (SVFUtil::isa<RetICFGNode>(node))
            continue;
        for (const auto* stmt : node->getSVFStmts())
        {
            if (SVFUtil::isa<LoadStmt>(stmt))
                result.push_back({node, stmt, "load"});
            else if (SVFUtil::isa<StoreStmt>(stmt))
                result.push_back({node, stmt, "store"});
        }
    }
    return result;
}

} // namespace SVF
