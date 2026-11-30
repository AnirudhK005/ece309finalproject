// src/memory/context_builder.cpp — YOU IMPLEMENT. Spec §4.4.

#include "memory/context_builder.h"
#include "util/min_heap.h"
#include <utility>

ContextPlan select_context(const std::vector<ContextItem>& items,
                           std::size_t budget, std::size_t keep_recent) {
    
    
    std::size_t total = 0;

    for(std::size_t i = 0; i < items.size(); i++){
        total += items[i].tokens;
    }

    std::size_t start = 0;

    if(keep_recent < items.size()){
        start = items.size() - keep_recent;
    }

    std::vector<bool> protect(items.size(), false);
    for(std::size_t i = 0; i < items.size(); i++){
        if(items[i].role == Role::System || items[i].pinned || i >= start){
            protect[i] = true;
        }
    }

    MinHeap<std::pair<int, std::size_t>> drops;
    if(total > budget){
        for(std::size_t i = 0; i < items.size(); i++){
            if(!protect[i] && !items[i].pinned && items[i].role != Role::System){
                int rank = drop_rank(items[i].role);
                drops.push({rank, i});
            }
        }
    }


    std::vector<bool> keep(items.size(), true);
    while(total > budget && !drops.empty()){
        std::pair<int, std::size_t> next = drops.pop();
        keep[next.second] = false;

        total -= items[next.second].tokens;
    }

    ContextPlan plan;
    std::size_t kept = 0;
    for(std::size_t i = 0; i < items.size(); i++){
        if(keep[i]){
            plan.keep.push_back(i);
            kept += items[i].tokens;
        }
    }

    plan.total_tokens = kept;
    plan.over_budget = kept > budget;
    return plan;


}
