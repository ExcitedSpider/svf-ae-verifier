#pragma once

#include "../Property.hpp"
#include "Util/ExtAPI.h"

namespace SVF {

struct CallRule {
    unsigned destination;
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
    auto* ext = ExtAPI::getExtAPI();
    // The predicate reads the annotation map without inserting missing entries.
    const auto annotated = [ext, callee](const char* family) {
        return ext->hasExtFuncAnnotation(callee, family);
    };
    const auto& name = callee->getName();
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

inline std::vector<Site> memorySites(const ICFG& icfg, bool deref)
{
    std::vector<Site> result;
    for (const auto& [id, node] : icfg)
    {
        if (const auto* call = SVFUtil::dyn_cast<CallICFGNode>(node))
        {
            if (deref && call->isIndirectCall())
                result.push_back({node, nullptr, "deref-indirect-call"});
            if (const auto rule = memoryCall(*call))
            {
                const auto& callee = call->getCalledFunction()->getName();
                result.push_back({node, nullptr, deref ? "deref-call-write" : "call-write", std::nullopt, callee});
                if (rule->source)
                    result.push_back({node, nullptr, deref ? "deref-call-read" : "call-read", std::nullopt, callee});
            }
            continue;
        }
        // Synthetic call and return effects are not individual access sites.
        if (SVFUtil::isa<RetICFGNode>(node))
            continue;
        for (const auto* stmt : node->getSVFStmts())
        {
            if (SVFUtil::isa<LoadStmt>(stmt))
                result.push_back({node, stmt, deref ? "deref-load" : "load"});
            else if (SVFUtil::isa<StoreStmt>(stmt))
                result.push_back({node, stmt, deref ? "deref-store" : "store"});
        }
    }
    return result;
}

} // namespace SVF
