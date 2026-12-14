#pragma once

#include "../Property.hpp"
#include "../MemoryAccesses.hpp"

namespace SVF {

class Dereference final : public Property {
public:
    std::string_view name() const override { return "deref"; }

    std::vector<Site> sites(const ICFG& icfg) const override
    {
        std::vector<Site> result;
        for (const auto& access : memoryAccesses(icfg))
            result.push_back({access.node, access.stmt, "deref-" + std::string(access.kind),
                              std::nullopt, access.callee});
        for (const auto& [id, node] : icfg)
            if (const auto* call = SVFUtil::dyn_cast<CallICFGNode>(node); call && call->isIndirectCall())
                result.push_back({node, nullptr, "deref-indirect-call"});
        return result;
    }

    Result check(const Site& site, const StateView& state, const TargetFacts&) const override
    {
        Result result{site, {}, Verdict::Unproved, "ae-no-state", {}};
        if (!state.reached(site.node))
            return result;

        const auto targets = state.addresses(pointer(site), site.node);
        result.reason = "ae-object-unknown";
        if (!targets)
            return result;
        result.evidence.push_back({"targets", IntervalValue(targets->size())});
        if (targets->empty())
            return result;

        bool freed = false;
        bool nonFunction = false;
        bool unknown = false;
        for (auto address : *targets)
        {
            if (state.isNull(address))
            {
                result.reason = "ae-invalid-if-reached";
                return result;
            }
            if (state.isFreed(address, site.node))
                freed = true;
            else if (state.isBlackHole(address))
                unknown = true;
            else if (const auto id = state.objectId(address, site.node))
                nonFunction |= site.kind == "deref-indirect-call" && !state.isFunctionObject(*id);
            else
                unknown = true;
        }
        if (freed)
            result.reason = "ae-freed-if-reached";
        else if (nonFunction)
            result.reason = "ae-non-function-if-reached";
        else if (unknown)
            result.reason = "ae-deref-unknown";
        else
        {
            result.verdict = Verdict::Proved;
            result.reason = "ae-valid-target";
        }
        return result;
    }

private:
    static const ValVar* pointer(const Site& site)
    {
        if (const auto* call = SVFUtil::dyn_cast<CallICFGNode>(site.node))
        {
            if (call->isIndirectCall())
                return SVFUtil::dyn_cast<ValVar>(call->getIndFunPtr());
            const auto rule = *memoryCall(*call);
            const auto arg = site.kind == "deref-call-read" ? *rule.source : *rule.destination;
            return arg < call->arg_size() ? call->getArgument(arg) : nullptr;
        }
        if (const auto* load = SVFUtil::dyn_cast<LoadStmt>(site.stmt))
            return load->getRHSVar();
        return SVFUtil::cast<StoreStmt>(site.stmt)->getLHSVar();
    }
};

} // namespace SVF
