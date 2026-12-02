// src/skills/skill_index.cpp — YOU IMPLEMENT. Spec §6.3.

#include "skills/skill_index.h"
#include "util/min_heap.h"
#include "util/text.h"
#include <utility>

namespace {

struct Hit {
    std::size_t score;
    std::size_t id;
};

struct Behind {

    bool operator()(const std::pair<std::size_t, std::size_t>& a, const std::pair<std::size_t, std::size_t>& b) const {
        if(a.first == b.first){
            return a.second > b.second;
        } else {
            return a.first < b.first;
        }
    }
};

}

void SkillIndex::add(std::size_t doc_id, std::string_view text) {

    std::vector<std::string> terms = unique_tokens(text);
    if(terms.empty()){
        return;
    }

    std::size_t at = 0;
    while(at < terms.size()){

        auto postingSlot = postings_.find(terms[at]);
        if(postingSlot == postings_.end()){
            postings_.insert({terms[at], std::vector<std::size_t>()});
            postingSlot = postings_.find(terms[at]);
        }

        postingSlot->second.push_back(doc_id);
        at++;
    }
}

const std::vector<std::size_t>* SkillIndex::postings(std::string_view word) const {

    if(word.empty()){
        return nullptr;
    } else {
        auto wordEntry = postings_.find(std::string(word));
        if(wordEntry == postings_.end()){
            return nullptr;
        }

        return &wordEntry->second;
    }
}

std::size_t SkillIndex::word_count() const noexcept {
    return postings_.size();
}

std::vector<std::size_t> SkillIndex::search(std::string_view query, std::size_t k) const {
    
    std::vector<std::size_t> result;
    std::vector<std::string> terms = unique_tokens(query);
    if(terms.empty() || k == 0){
        return result;
    }

    std::unordered_map<std::size_t, std::size_t> docScores;
    std::size_t t = 0;
    while(t < terms.size()){

        auto termEntry = postings_.find(terms[t]);
        t++;
        if(termEntry == postings_.end()){
            continue;
        }

        const std::vector<std::size_t>& docList = termEntry->second;
        for(std::size_t p = 0; p < docList.size(); p++){

            auto scoreEntry = docScores.find(docList[p]);
            if(scoreEntry == docScores.end()){
                docScores.insert({docList[p], 1});
            } else {
                scoreEntry->second = scoreEntry->second + 1;
            }

        }

    }

    if(docScores.empty()){
        return result;
    }

    std::vector<Hit> hits;
    auto scoreIt = docScores.begin();

    while(scoreIt != docScores.end()){
        Hit entry;
        entry.score = scoreIt->second;
        entry.id = scoreIt->first;
        hits.push_back(entry);
        ++scoreIt;

    }

    std::vector<std::pair<std::size_t, std::size_t>> scoredDocs;
    std::size_t h = 0;
    while(h < hits.size()){
        scoredDocs.push_back({hits[h].score, hits[h].id});
        h++;
    }

    std::vector<std::pair<std::size_t, std::size_t>> topDocs = top_k(scoredDocs, k, Behind());

    std::size_t i = 0;
    while(i < topDocs.size()){
        result.push_back(topDocs[i].second);
        i++;
    }


    while(result.size() > k){
        result.pop_back();
    }

    return result;

}
