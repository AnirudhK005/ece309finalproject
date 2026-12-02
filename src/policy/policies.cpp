// src/policy/policies.cpp — YOU IMPLEMENT. Spec §5.2.

#include "policy/policies.h"

#include <utility>

AllowlistPolicy::AllowlistPolicy(const std::vector<std::string>& programs) {
    std::size_t at = 0;

    while(at < programs.size()){
        programs_.insert(programs[at]);
        at++;
    }

}

Decision AllowlistPolicy::evaluate(const CommandRequest& req) {
    bool listed = false;
    auto entry = programs_.begin();

    while(entry != programs_.end()){

        if(*entry == req.program){
            listed = true;
        }

        ++entry;
    }

    if(listed){
        return Decision::allow("'" + req.program + "' is allowed", name());
    } else {
        return Decision::deny("'" + req.program + "' isnt allowed", name());
    }
}


ArgumentPatternPolicy::ArgumentPatternPolicy(std::vector<std::string> patterns)
    : patterns_(std::move(patterns)) {}

Decision ArgumentPatternPolicy::evaluate(const CommandRequest& req) {
    std::string line = req.command_line();
    std::string hit;
    std::size_t matches = 0;

    std::size_t at = 0;
    while(at < patterns_.size()){

        if(!patterns_[at].empty() && line.find(patterns_[at]) != std::string::npos){
            matches++;
            if(hit.empty()){
                hit = patterns_[at];
            }
        }

        at++;
    }

    if(matches > 0){
        return Decision::deny("Bad pattern " + hit, name());
    }

    return Decision::allow("Pattern is good", name());
}

ConfirmPolicy::ConfirmPolicy(const std::vector<std::string>& programs) {
    std::size_t at = 0;
    while(at < programs.size()){
        programs_.insert(programs[at]);
        at++;
    }
}

Decision ConfirmPolicy::evaluate(const CommandRequest& req) {
    bool listed = false;
    auto entry = programs_.begin();
    while(entry != programs_.end()){

        if(*entry == req.program){
            listed = true;
        }

        ++entry;
    }

    if(listed){
        return Decision::ask("'" + req.program + "' confirm", name());
    } else {
        return Decision::allow("'" + req.program + "' is good", name());
    }

}

RateLimitPolicy::RateLimitPolicy(std::size_t max_commands, double window_seconds, const Clock& clock)
    : max_(max_commands), window_(window_seconds), clock_(clock) {}

Decision RateLimitPolicy::evaluate(const CommandRequest& req) {
    (void)req;

    if(max_ == 0){
        return Decision::deny("too much requests", name());
    }

    double now = clock_.now_seconds();

    while(!times_.empty()){
        double age = now - times_.front();

        if(age >= window_){
            times_.pop();
        } else {
            break;
        }
        
    }

    std::queue<double> scan = times_;
    std::size_t used = 0;
    while(!scan.empty()){
        used++;
        scan.pop();
    }

    if(used >= max_){
        return Decision::deny("too much requests", name());
    }

    times_.push(now);
    return Decision::allow("allowed", name());
}

std::size_t RateLimitPolicy::tracked() const noexcept { return times_.size(); }
