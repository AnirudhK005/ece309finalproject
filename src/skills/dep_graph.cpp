// src/skills/dep_graph.cpp — YOU IMPLEMENT. Spec §6.2.

#include "skills/dep_graph.h"
#include <queue>
#include <utility>
#include "util/min_heap.h"


bool DepGraph::add_node(const std::string& name) {
    auto added = requires_.insert({name, std::vector<std::string>()});
    required_by_.insert({name, std::vector<std::string>()});
    return added.second;
}

bool DepGraph::add_edge(const std::string& from, const std::string& to) {
    auto it = requires_.find(from);
    if(it == requires_.end()){
        return false;
    }

    for(const std::string& check : it->second){
        if(check == to){
            return false;
        }
    }

    auto back = required_by_.find(to);
    if(back != required_by_.end()){
        for(const std::string& other : back->second){
            if(other == from){
                return false;
            }
        }
    }

    it->second.push_back(to);
    required_by_[to].push_back(from);
    return true;

}

bool DepGraph::has_node(const std::string& name) const {
    if(requires_.find(name) == requires_.end()){
        return false;
    }

    return true;
}

std::size_t DepGraph::node_count() const noexcept {
    return requires_.size();
}

const std::vector<std::string>& DepGraph::requirements(const std::string& name) const {
    (void)name;
    static const std::vector<std::string> kNone;

    auto it = requires_.find(name);
    if(it == requires_.end()){
        return kNone;
    }

    return it->second;
    
}

bool DepGraph::order_from(const std::string& root, std::vector<std::string>* out,
                          std::string* error) const {

    if(!has_node(root)){
        *error = "unknown: " + root;
        return false;
    } else {
        out->clear();
        std::unordered_set<std::string> visited;
        std::unordered_set<std::string> done;
        std::vector<std::string> path;

        visited.clear();
        done.clear();
        path.clear();
        return dfs(root, visited, done, path, out, error);
    }
    
}

std::vector<std::string> DepGraph::dependents(const std::string& name) const {
    std::queue<std::string> waiting;
    std::unordered_set<std::string> seen;
    std::unordered_map<std::string, int> distance;
    MinHeap<std::pair<int, std::string>> found;

    waiting.push(name);
    seen.insert(name);
    distance[name] = 0;

    int level = 0;
    while(!waiting.empty()){
        std::size_t width = waiting.size();
        for(std::size_t k = 0; k < width; k++){
            std::string node = waiting.front();
            waiting.pop();

            auto it = required_by_.find(node);
            if(it == required_by_.end()){
                continue;
            }

            for(const std::string& from : it->second){
                if(seen.find(from) == seen.end()){
                    seen.insert(from);
                    distance[from] = level + 1;
                    waiting.push(from);
                    found.push({distance[node] + 1, from});
                }
            }
        }

        level++;
    }


    std::vector<std::string> result;
    while(!found.empty()){
        std::pair<int, std::string> entry = found.pop();
        result.push_back(entry.second);
    }

    return result;
}

bool DepGraph::dfs(const std::string& node, std::unordered_set<std::string>& visited,
                   std::unordered_set<std::string>& done,
                   std::vector<std::string>& path, std::vector<std::string>* out,
                   std::string* error) const {

    visited.insert(node);
    path.push_back(node);
    auto it = requires_.find(node);

    if(it != requires_.end()){
        for(const std::string& next : it->second){
            if(done.find(next) != done.end()){
                continue;
            }

            if(visited.find(next) != visited.end()){
                std::size_t at = 0;
                while(path[at] != next){
                    at++;
                }

                std::vector<std::string> loop;
                for(std::size_t i = at; i < path.size(); i++){
                    loop.push_back(path[i]);
                }

                loop.push_back(next);

                std::string text = "cycle: ";
                for(std::size_t i = 0; i < loop.size(); i++){
                    if(i > 0){
                        text += " -> ";
                    }

                    text += loop[i];
                }

                *error = text;
                return false;
            }

            if(requires_.find(next) == requires_.end()){
                *error = "missing: " + next + " (required by " + node + ")";
                return false;
            }


            if(visited.find(next) == visited.end()){
                if(!dfs(next, visited, done, path, out, error)){
                    return false;
                }
            }
        }
    }

    out->push_back(node);
    done.insert(node);
    path.pop_back();
    return true;

}
