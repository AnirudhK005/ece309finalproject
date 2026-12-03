// src/policy/policy_chain.cpp — YOU IMPLEMENT. Spec §5.3.

#include "policy/policy_chain.h"

#include <utility>

bool PolicyChain::add(std::unique_ptr<Policy> child) {

    if(child != nullptr){
        children_.push_back(std::move(child));
        return true;

    }

    return false;
}

std::size_t PolicyChain::size() const noexcept { return children_.size(); }

Decision PolicyChain::evaluate(const CommandRequest& req) {

    if(children_.empty()){
        return Decision::deny("Deny", name());
    }


    Decision ask1;
    Decision::Kind worst = Decision::Kind::Allow;
    std::size_t count = children_.size();
    std::size_t i = 0;

    while(i < count){
        Decision decision = children_[i]->evaluate(req);

        if(decision.kind == Decision::Kind::Ask){

            if(worst == Decision::Kind::Allow){
                ask1 = decision;
            }

            worst = Decision::Kind::Ask;
        }

        if(decision.kind == Decision::Kind::Deny){
            return decision;
        }

        i++;

    }

    if(worst == Decision::Kind::Allow){
        return Decision::allow("Allowed", name());
    }

    return ask1;
    
}
