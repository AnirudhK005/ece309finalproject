// src/memory/context_builder.cpp — YOU IMPLEMENT. Spec §4.4.

#include "memory/context_builder.h"
#include "util/min_heap.h"
#include <utility>

ContextPlan select_context(const std::vector<ContextItem>& items,
                           std::size_t budget, std::size_t keep_recent) {
    
    
    const std::size_t count = items.size();
    std::size_t recent1 = count;

    if(keep_recent >= count){
        recent1 = 0;
    } else {
        recent1 = count - keep_recent;
    }

    std::size_t everything = 0;
    for(const ContextItem& entry : items){
        everything += entry.tokens;
    }

    std::size_t excess = 0;
    if(everything > budget){
        excess = everything - budget;
    }


    std::vector<char> gone(count, 0);
    std::size_t newTokens = 0;

    if(excess > 0){
        
        MinHeap<std::pair<int, std::size_t>> order;
        for(std::size_t i = 0; i < recent1; i++){

            if(items[i].pinned || items[i].role == Role::System || i >= recent1){
                continue;
            }

            order.push(std::make_pair(drop_rank(items[i].role), i));
        }

        while(newTokens < excess && !order.empty()){
            std::pair<int, std::size_t> next = order.pop();
            std::size_t slot = next.second;

            if(gone[slot] == 0){
                gone[slot] = 1;
                newTokens += items[slot].tokens;
            }

        }

    }

    ContextPlan plan;
    std::size_t kept = 0;

    for(std::size_t i = 0; i < count; i++){
        if(gone[i] == 0){
            plan.keep.push_back(i);
            kept += items[i].tokens;
        }
    }

    plan.total_tokens = kept;
    plan.over_budget = kept > budget && everything - newTokens > budget;
    return plan;


}
