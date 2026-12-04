// tests/final/test_final.cpp — YOUR TEST SUITE (spec §8).
//
// You need at least 20 tests. The 8 examples below are given and count:
//   Memory  (4): heap, lru, bst, ctx
//   Policy  (2): pol x2
//   Skills  (2): graph, index
// Write at least 12 more of your own, covering the list in spec §8.
// Name tests <area>_<what> with the areas heap, lru, bst, ctx, pol, graph,
// index, so the summary groups them.
//
//   ./build/test_final              run everything
//   ./build/test_final lru_         only tests whose names start with lru_
//   ./build/test_final =lru_evicts_least_recently_used    one test, exactly
//   ./build/test_final --list       list test names
//
// If a sanitizer error (ASan/UBSan) aborts the run, the tests after it do
// not run: rerun the failing test alone with =its_name and read the FIRST
// stack frame that is in your own file.
//
// CHECK_EQ(a, b) prints both values when it fails (vectors too), so prefer
// it over CHECK(a == b).
//
// Helpers you can use (tests/test_helpers.h): TempDir, write_text,
// write_skill, FixedPolicy, ScriptedConfirmer, LinesInput, StringOutput,
// parse_ok, args1. ManualClock is in policy/policy.h.

#include "../mini_test.h"
#include "../test_helpers.h"

#include "memory/context_builder.h"
#include "memory/memory_index.h"
#include "memory/memory_store.h"
#include "policy/policies.h"
#include "policy/policy_chain.h"
#include "skills/dep_graph.h"
#include "skills/skill_catalog.h"
#include "skills/skill_index.h"
#include "util/lru_cache.h"
#include "util/min_heap.h"

#include <cstdint>
#include <memory>
#include <string>
#include <utility>
#include <vector>
#include <algorithm>
#include <chrono>
#include <functional>
#include <iostream>
#include <stdexcept>

// =========================================================================
// Memory — 4 examples
// =========================================================================

// Example 1 (heap): items come back smallest first, duplicates included.
TEST(heap_pops_in_order) {
    MinHeap<int> h;
    for (int x : {5, 1, 4, 1, 3}) h.push(x);
    CHECK_EQ(h.size(), std::size_t{5});
    CHECK_EQ(h.top(), 1);
    std::vector<int> got;
    while (!h.empty()) got.push_back(h.pop());
    CHECK_EQ(got, (std::vector<int>{1, 1, 3, 4, 5}));
}

// Example 2 (lru): the least recently USED entry is evicted, and get()
// counts as a use.
TEST(lru_evicts_least_recently_used) {
    LruCache<std::string, int> c(2);
    c.put("a", 1);
    c.put("b", 2);
    REQUIRE(c.get("a") != nullptr);   // "a" is now the most recent
    c.put("c", 3);                    // full: "b" must go
    CHECK(c.contains("a"));
    CHECK(!c.contains("b"));
    CHECK_EQ(c.keys_mru_to_lru(), (std::vector<std::string>{"c", "a"}));
    CHECK_EQ(c.stats().evictions, std::size_t{1});
}

// Example 3 (bst): removing a node with two children keeps the tree sorted,
// keeps every other record, and lowers size() by exactly one.
TEST(bst_remove_two_children) {
    MemoryIndex t;
    for (std::uint64_t id : {50, 30, 70, 60, 80}) REQUIRE(t.insert(MemoryRecord{id, "m" + std::to_string(id)}));
    REQUIRE(t.remove(70));
    std::vector<std::uint64_t> ids;
    t.for_each_in_order([&](const MemoryRecord& r) { ids.push_back(r.id); });
    CHECK_EQ(ids, (std::vector<std::uint64_t>{30, 50, 60, 80}));
    CHECK(t.find(70) == nullptr);
    REQUIRE(t.find(80) != nullptr);
    CHECK_EQ(t.find(80)->text, std::string("m80"));
    CHECK_EQ(t.size(), std::size_t{4});
}

// Example 4 (ctx): the worked example in spec §4.4.
TEST(ctx_spec_example) {
    std::vector<ContextItem> items{
        {Role::System, 10, false},     // 0  protected
        {Role::User, 10, false},       // 1
        {Role::Assistant, 10, false},  // 2  dropped 3rd (oldest assistant)
        {Role::Tool, 10, false},       // 3  dropped 1st
        {Role::Assistant, 10, false},  // 4
        {Role::Tool, 10, false},       // 5  dropped 2nd
        {Role::User, 10, false},       // 6  recent: protected
        {Role::Assistant, 10, false}}; // 7  recent: protected
    ContextPlan p = select_context(items, 50, 2);
    CHECK_EQ(p.keep, (std::vector<std::size_t>{0, 1, 4, 6, 7}));
    CHECK_EQ(p.total_tokens, std::size_t{50});
    CHECK(!p.over_budget);
}

// =========================================================================
// Policy — 2 examples
// =========================================================================

// Example 5 (pol): the sliding window. A request exactly `window` seconds
// after an allowed one no longer counts it.
TEST(pol_rate_limit_window_boundary) {
    ManualClock clock(100);
    RateLimitPolicy p(2, 10.0, clock);   // at most 2 per 10 s
    CommandRequest req;
    req.program = "ls";
    CHECK(p.evaluate(req).kind == Decision::Kind::Allow);   // t = 100
    clock.advance(1);
    CHECK(p.evaluate(req).kind == Decision::Kind::Allow);   // t = 101
    clock.advance(1);
    CHECK(p.evaluate(req).kind == Decision::Kind::Deny);    // t = 102: two in the window
    clock.advance(8);
    CHECK(p.evaluate(req).kind == Decision::Kind::Allow);   // t = 110: 100 has left (110 - 100 = 10)
    CHECK(p.tracked() <= 2u);
}

// Example 6 (pol): first Deny wins and later policies are not asked; with no
// Deny, the FIRST Ask is returned unchanged.
TEST(pol_chain_first_deny_stops_first_ask_wins) {
    auto ask1 = std::make_unique<FixedPolicy>(Decision::Kind::Ask, "ask1");
    auto ask2 = std::make_unique<FixedPolicy>(Decision::Kind::Ask, "ask2");
    PolicyChain chain;
    REQUIRE(chain.add(std::make_unique<FixedPolicy>(Decision::Kind::Allow, "ok")));
    REQUIRE(chain.add(std::move(ask1)));
    REQUIRE(chain.add(std::move(ask2)));
    CommandRequest req;
    req.program = "git";
    Decision d = chain.evaluate(req);
    CHECK(d.kind == Decision::Kind::Ask);
    CHECK_EQ(d.policy, std::string("ask1"));

    auto deny = std::make_unique<FixedPolicy>(Decision::Kind::Deny, "no");
    auto after = std::make_unique<FixedPolicy>(Decision::Kind::Allow, "after");
    FixedPolicy* after_ptr = after.get();   // still valid: the chain owns it now
    REQUIRE(chain.add(std::move(deny)));
    REQUIRE(chain.add(std::move(after)));
    d = chain.evaluate(req);
    CHECK(d.kind == Decision::Kind::Deny);
    CHECK_EQ(d.policy, std::string("no"));
    CHECK_EQ(after_ptr->calls, 0);     // never evaluated: the chain stopped at the Deny
}

// =========================================================================
// Skills — 2 examples
// =========================================================================

// Example 7 (graph): post-order load order, and a cycle message that lists
// only the nodes still on the DFS path (b is already finished).
TEST(graph_order_and_cycle_message) {
    DepGraph g;
    for (const char* n : {"a", "b", "c", "d"}) g.add_node(n);
    g.add_edge("a", "b");   // a requires b
    g.add_edge("a", "c");
    g.add_edge("b", "d");
    g.add_edge("c", "d");   // diamond: d is reached twice, but it is not a cycle
    std::vector<std::string> order;
    std::string error;
    REQUIRE(g.order_from("a", &order, &error));
    CHECK_EQ(order, (std::vector<std::string>{"d", "b", "c", "a"}));

    g.add_edge("c", "a");   // now a -> c -> a is a cycle
    CHECK(!g.order_from("a", &order, &error));
    CHECK_EQ(error, std::string("cycle: a -> c -> a"));
}

// Example 8 (index): rank by number of distinct query words; ties go to the
// smaller doc id.
TEST(index_ranking_and_ties) {
    SkillIndex ix;
    ix.add(0, "format numbers");
    ix.add(1, "csv report with table and numbers");
    ix.add(2, "table format");
    ix.add(3, "unrelated");
    CHECK_EQ(ix.search("csv table numbers", 10), (std::vector<std::size_t>{1, 0, 2}));
    CHECK_EQ(ix.search("format table", 1), (std::vector<std::size_t>{2}));
    REQUIRE(ix.postings("numbers") != nullptr);
    CHECK_EQ(*ix.postings("numbers"), (std::vector<std::size_t>{0, 1}));
}

// =========================================================================
// Your tests (at least 12 more). Spec §8 lists what they must cover.
// =========================================================================

namespace {

std::uint64_t randomNumber(std::uint64_t& state) {
    state = state * 6364136223846793005ULL + 1442695040888963407ULL;
    return state >> 33;
}


double elapsedMs(std::chrono::steady_clock::time_point begin) {
    auto x = std::chrono::steady_clock::now() - begin;
    return std::chrono::duration<double, std::milli>(x).count();
}

CommandRequest request(const std::string& program, const std::vector<std::string>& args) {
    CommandRequest req;
    req.program = program;
    req.args = args;
    return req;
}

bool cacheConsistent(const LruCache<int, int>& c) {
    std::vector<int> keys = c.keys_mru_to_lru();
    std::vector<int> sorted = keys;
    std::sort(sorted.begin(), sorted.end());
    bool noRepeats = std::adjacent_find(sorted.begin(), sorted.end()) == sorted.end();
    bool allPresent = true;

    for(int key : keys){
        if(!c.contains(key)){
            allPresent = false;
        }
    }

    return keys.size() == c.size() && c.size() <= c.capacity() && noRepeats && allPresent;
}

bool plausible(const std::vector<ContextItem>& items, const ContextPlan& plan, std::size_t budget) {

    std::size_t sum = 0;
    for(std::size_t index : plan.keep){
        sum += items[index].tokens;
    }

    bool ascending = std::is_sorted(plan.keep.begin(), plan.keep.end());
    bool fits = plan.over_budget || plan.total_tokens <= budget;
    return sum == plan.total_tokens && ascending && fits;
}

bool ascendingAndCounted(const MemoryIndex& t) {
    std::vector<std::uint64_t> ids;
    t.for_each_in_order([&](const MemoryRecord& r) { ids.push_back(r.id); });
    bool strict = std::adjacent_find(ids.begin(), ids.end(), std::greater_equal<std::uint64_t>()) == ids.end();
    return strict && ids.size() == t.size();
}

}

TEST(emptythrowsTopK) {

    MinHeap<std::string> words;
    CHECK_THROWS(words.top(), std::out_of_range);
    CHECK_THROWS(words.pop(), std::out_of_range);
    words.push("b");
    words.push("a");

    CHECK_EQ(words.pop(), std::string("a"));
    CHECK_EQ(words.pop(), std::string("b"));
    CHECK_THROWS(words.pop(), std::out_of_range);

    MinHeap<int, std::greater<int>> biggest;
    for(int x : {8, 2, 8, 5, 11, 2}){
        biggest.push(x);
    }

    std::vector<int> out;
    while(!biggest.empty()){
        out.push_back(biggest.pop());
    }

    CHECK_EQ(out, (std::vector<int>{11, 8, 8, 5, 2, 2}));

    std::vector<int> three{6, 2, 9};
    CHECK(top_k(three, 0).empty());
    CHECK_EQ(top_k(three, 2), (std::vector<int>{9, 6}));
    CHECK_EQ(top_k(three, 8), (std::vector<int>{9, 6, 2}));
    std::vector<int> nothing;
    CHECK(top_k(nothing, 4).empty());

    std::uint64_t state = 424242;
    std::vector<int> data;
    
    for(int i = 0; i < 1500; i++){
        data.push_back(static_cast<int>(randomNumber(state) % 97));
    }

    std::vector<int> descending = data;
    std::sort(descending.begin(), descending.end(), std::greater<int>());
    std::size_t sizes[] = {2, 15, 64, 1500, 2600};

    for(std::size_t k : sizes){
        std::size_t take = descending.size();
        
        if(k < take){
            take = k;
        }

        std::vector<int> expected(descending.begin(), descending.begin() + static_cast<std::ptrdiff_t>(take));
        CHECK_EQ(top_k(data, k), expected);

        MinHeap<int, std::greater<int>> viaHeap;
        for(int x : data){
            viaHeap.push(x);
        }


        std::vector<int> popped;
        while(popped.size() < take){

            popped.push_back(viaHeap.pop());
        }

        CHECK_EQ(popped, expected);
    }


}


TEST(timeandSortTopK) {
    std::uint64_t state = 808;
    std::vector<int> data;

    for(int i = 0; i < 100000; i++){
        data.push_back(static_cast<int>(randomNumber(state) % 1000003));
    }

    auto started = std::chrono::steady_clock::now();
    std::vector<int> ten = top_k(data, 10);
    double heapTime = elapsedMs(started);

    std::vector<int> ordered = data;
    started = std::chrono::steady_clock::now();

    std::sort(ordered.begin(), ordered.end(), std::greater<int>());
    double sortTime = elapsedMs(started);

    std::cout << "top_k " << heapTime << " ms, sort " << sortTime << " ms\n";
    CHECK_EQ(ten, (std::vector<int>(ordered.begin(), ordered.begin() + 10)));

    std::vector<int> partial = data;
    std::nth_element(partial.begin(), partial.begin() + 9, partial.end(), std::greater<int>());
    CHECK_EQ(ten.back(), partial[9]);
    CHECK(std::is_sorted(ten.begin(), ten.end(), std::greater<int>()));
}

TEST(countsCapacitytest) {

    LruCache<int, int> nothing(0);
    CHECK(nothing.get(1) == nullptr);
    nothing.put(1, 1);
    CHECK(!nothing.contains(1));
    CHECK_EQ(nothing.size(), std::size_t{0});

    LruCache<int, int> single(1);
    single.put(7, 1);
    single.put(8, 1);
    CHECK(!single.contains(7));
    CHECK_EQ(single.stats().evictions, std::size_t{1});
    single.put(8, 2);
    CHECK_EQ(single.stats().evictions, std::size_t{1});
    CHECK_EQ(*single.get(8), 2);
    CHECK(single.erase(8));
    single.put(9, 1);
    CHECK_EQ(single.keys_mru_to_lru(), (std::vector<int>{9}));

    LruCache<int, int> c(3);
    c.put(1, 1);
    c.put(2, 1);
    c.put(3, 1);

    CHECK(c.get(1) != nullptr);
    CHECK(c.get(5) == nullptr);
    c.put(4, 1);
    CHECK(c.get(2) == nullptr);
    CHECK(c.get(3) != nullptr);
    CHECK(c.get(4) != nullptr);

    CHECK_EQ(c.stats().hits, std::size_t{3});
    CHECK_EQ(c.stats().misses, std::size_t{2});
    CHECK_EQ(c.stats().evictions, std::size_t{1});
    CHECK(cacheConsistent(c));
    CHECK(cacheConsistent(single));
    CHECK(cacheConsistent(nothing));



}

TEST(overwriteAndErase) {
    LruCache<int, int> c(6);

    for(int key = 1; key <= 6; key++){
        c.put(key, 0);
    }

    c.put(4, 9);
    CHECK_EQ(c.size(), std::size_t{6});
    CHECK_EQ(c.stats().evictions, std::size_t{0});
    CHECK_EQ(c.keys_mru_to_lru(), (std::vector<int>{4, 6, 5, 3, 2, 1}));
    CHECK_EQ(*c.get(4), 9);
    CHECK(cacheConsistent(c));

    CHECK(c.erase(1));
    CHECK_EQ(c.keys_mru_to_lru(), (std::vector<int>{4, 6, 5, 3, 2}));
    CHECK(c.erase(4));
    CHECK_EQ(c.keys_mru_to_lru(), (std::vector<int>{6, 5, 3, 2}));
    CHECK(c.erase(3));
    CHECK_EQ(c.keys_mru_to_lru(), (std::vector<int>{6, 5, 2}));
    CHECK(!c.erase(99));
    CHECK(cacheConsistent(c));

    c.put(10, 0);
    c.put(11, 0);
    c.put(12, 0);
    c.put(13, 0);
    CHECK_EQ(c.keys_mru_to_lru(), (std::vector<int>{13, 12, 11, 10, 6, 5}));
    CHECK_EQ(c.stats().evictions, std::size_t{1});
    CHECK(cacheConsistent(c));
}

TEST(removeAndDup) {

    MemoryIndex t;
    for(std::uint64_t id : {9, 5, 12, 3, 7, 15, 14}){
        REQUIRE(t.insert(MemoryRecord{id, "a"}));
    }

    CHECK(!t.insert(MemoryRecord{7, "b"}));
    CHECK_EQ(t.size(), std::size_t{7});
    CHECK_EQ(t.find(7)->text, std::string("a"));
    CHECK(t.find(8) == nullptr);

    std::vector<std::uint64_t> seen;
    auto collect = [&]() {
        seen.clear();
        t.for_each_in_order([&](const MemoryRecord& r) { seen.push_back(r.id); });
        CHECK(ascendingAndCounted(t));
    };

    collect();
    CHECK_EQ(seen, (std::vector<std::uint64_t>{3, 5, 7, 9, 12, 14, 15}));

    CHECK(t.remove(3));
    collect();
    CHECK_EQ(seen, (std::vector<std::uint64_t>{5, 7, 9, 12, 14, 15}));
    CHECK(t.remove(15));
    CHECK(t.remove(12));
    collect();
    CHECK_EQ(seen, (std::vector<std::uint64_t>{5, 7, 9, 14}));
    CHECK(t.remove(9));
    collect();
    CHECK_EQ(seen, (std::vector<std::uint64_t>{5, 7, 14}));
    CHECK(!t.remove(9));
    CHECK_EQ(t.size(), std::size_t{3});

    MemoryIndex u;
    for(std::uint64_t id : {20, 10, 30, 25, 27}){
        REQUIRE(u.insert(MemoryRecord{id, ""}));
    }

    CHECK(u.remove(20));
    REQUIRE(u.find(27) != nullptr);
    CHECK_EQ(u.size(), std::size_t{4});

    for(std::uint64_t id : {5, 7, 14}){
        CHECK(t.remove(id));
    }

    CHECK_EQ(t.size(), std::size_t{0});
    CHECK_EQ(t.height(), std::size_t{0});
    CHECK(t.insert(MemoryRecord{2, ""}));
}

TEST(heightTest) {
    MemoryIndex t;
    for(std::uint64_t id : {8, 4, 12, 2, 6, 10, 14}){
        REQUIRE(t.insert(MemoryRecord{id, ""}));
    }
    CHECK_EQ(t.height(), std::size_t{3});
    CHECK(t.insert(MemoryRecord{1, ""}));
    CHECK_EQ(t.height(), std::size_t{4});

    MemoryIndex inOrder;
    std::vector<std::uint64_t> ids;
    for(std::uint64_t id = 1; id <= 1000; id++){
        inOrder.insert(MemoryRecord{id, ""});
        ids.push_back(id);
    }

    std::uint64_t state = 31;
    for(std::size_t i = ids.size(); i > 1; i--){
        std::size_t j = static_cast<std::size_t>(randomNumber(state) % i);
        std::swap(ids[i - 1], ids[j]);
    }
    MemoryIndex mixed;
    for(std::uint64_t id : ids){
        mixed.insert(MemoryRecord{id, ""});
    }

    std::cout << "heights " << inOrder.height() << " " << mixed.height() << "\n";
    CHECK_EQ(inOrder.height(), std::size_t{1000});
    CHECK(mixed.height() <= 40u);
    CHECK(mixed.height() >= 10u);
    CHECK_EQ(mixed.size(), std::size_t{1000});
    CHECK(ascendingAndCounted(inOrder));
    CHECK(ascendingAndCounted(mixed));
}

TEST(protectedDroptest) {
    std::vector<ContextItem> mixed{
        {Role::System, 7, false},
        {Role::Tool, 20, true},
        {Role::Assistant, 15, false},
        {Role::Tool, 9, false},
        {Role::User, 11, false},
        {Role::Assistant, 6, false}};

    ContextPlan tight = select_context(mixed, 30, 2);
    CHECK_EQ(tight.keep, (std::vector<std::size_t>{0, 1, 4, 5}));
    CHECK_EQ(tight.total_tokens, std::size_t{44});
    CHECK(tight.over_budget);
    CHECK(!select_context(mixed, 50, 2).over_budget);
    CHECK_EQ(select_context(mixed, 60, 2).keep, (std::vector<std::size_t>{0, 1, 2, 4, 5}));
    CHECK_EQ(select_context(mixed, 0, 0).keep, (std::vector<std::size_t>{0, 1}));
    CHECK(plausible(mixed, tight, 30));

    for(std::size_t budget : {0u, 25u, 44u, 50u, 60u, 70u, 100u}){
        CHECK(plausible(mixed, select_context(mixed, budget, 2), budget));
    }

    std::vector<ContextItem> even{
        {Role::User, 4, false},
        {Role::Assistant, 4, false},
        {Role::Tool, 4, false},
        {Role::Assistant, 4, false},
        {Role::Tool, 4, false},
        {Role::User, 4, false},
        {Role::Tool, 4, false},
        {Role::User, 4, false}};

    CHECK_EQ(select_context(even, 28, 1).keep, (std::vector<std::size_t>{0, 1, 3, 4, 5, 6, 7}));
    CHECK_EQ(select_context(even, 20, 1).keep, (std::vector<std::size_t>{0, 1, 3, 5, 7}));
    CHECK_EQ(select_context(even, 12, 1).keep, (std::vector<std::size_t>{0, 5, 7}));
    ContextPlan last = select_context(even, 0, 1);

    CHECK_EQ(last.keep, (std::vector<std::size_t>{7}));
    CHECK(last.over_budget);
    CHECK(plausible(even, last, 0));

    for(std::size_t budget : {4u, 8u, 12u, 16u, 20u, 24u, 28u, 32u}){
        CHECK(plausible(even, select_context(even, budget, 1), budget));
    }

}

TEST(policyOutcomes) {
    AllowlistPolicy allow({"ls", "cat"});
    CHECK(allow.evaluate(request("cat", {})).kind == Decision::Kind::Allow);
    CHECK(allow.evaluate(request("catx", {})).kind == Decision::Kind::Deny);
    Decision d = allow.evaluate(request("sh", {}));
    CHECK(d.kind == Decision::Kind::Deny);
    CHECK_EQ(d.policy, std::string("allowlist"));
    CHECK(!d.reason.empty());

    ConfirmPolicy confirm({"make"});
    CHECK(confirm.evaluate(request("ls", {})).kind == Decision::Kind::Allow);
    d = confirm.evaluate(request("make", {}));
    CHECK(d.kind == Decision::Kind::Ask);
    CHECK_EQ(d.policy, std::string("confirm"));

    ArgumentPatternPolicy patterns({"&&", "test ", "|", ""});
    CHECK(patterns.evaluate(request("hello", {})).kind == Decision::Kind::Allow);
    CHECK(patterns.evaluate(request("bye", {"x|y"})).kind == Decision::Kind::Deny);
    CHECK(patterns.evaluate(request("test", {"x"})).kind == Decision::Kind::Deny);
    CHECK(patterns.evaluate(request("testing", {})).kind == Decision::Kind::Allow);
    CHECK_EQ(patterns.evaluate(request("hello", {"&&"})).policy, std::string("patterns"));
}

TEST(chainTest) {
    CommandRequest req = request("x", {});

    PolicyChain askThenDeny;
    REQUIRE(askThenDeny.add(std::make_unique<FixedPolicy>(Decision::Kind::Ask, "Ask")));
    REQUIRE(askThenDeny.add(std::make_unique<FixedPolicy>(Decision::Kind::Deny, "Deny")));
    Decision d = askThenDeny.evaluate(req);
    CHECK(d.kind == Decision::Kind::Deny);
    CHECK_EQ(d.policy, std::string("Deny"));

    auto inner = std::make_unique<PolicyChain>();
    REQUIRE(inner->add(std::make_unique<FixedPolicy>(Decision::Kind::Ask, "leaf")));
    PolicyChain outer;
    REQUIRE(outer.add(std::move(inner)));
    REQUIRE(outer.add(std::make_unique<FixedPolicy>(Decision::Kind::Allow, "Ok")));
    d = outer.evaluate(req);
    CHECK(d.kind == Decision::Kind::Ask);
    CHECK_EQ(d.policy, std::string("leaf"));

    PolicyChain none;
    d = none.evaluate(req);
    CHECK(d.kind == Decision::Kind::Deny);
    CHECK_EQ(d.policy, std::string("chain"));
    CHECK(!none.add(nullptr));
    CHECK_EQ(none.size(), std::size_t{0});

    PolicyChain calm;
    REQUIRE(calm.add(std::make_unique<FixedPolicy>(Decision::Kind::Allow, "Ok")));
    d = calm.evaluate(req);
    CHECK(d.kind == Decision::Kind::Allow);
    CHECK_EQ(d.policy, std::string("chain"));
    CHECK(!d.reason.empty());
}

TEST(chainErrorTest) {
    DepGraph chain;
    for(const char* n : {"a", "b", "c"}){
        chain.add_node(n);
    }
    std::vector<std::pair<std::string, std::string>> links{{"a", "b"}, {"b", "c"}};
    for(const auto& link : links){
        chain.add_edge(link.first, link.second);
    }
    std::vector<std::string> chainOrder;
    std::string chainError;
    REQUIRE(chain.order_from("a", &chainOrder, &chainError));
    CHECK_EQ(chainOrder, (std::vector<std::string>{"c", "b", "a"}));
    for(const auto& link : links){
        auto user = std::find(chainOrder.begin(), chainOrder.end(), link.first);
        auto needed = std::find(chainOrder.begin(), chainOrder.end(), link.second);
        CHECK(needed < user);
    }

    struct Scenario {
        std::vector<std::string> nodes;
        std::vector<std::vector<std::string>> edges;
        std::string root;
        std::string message;
    };

    std::vector<Scenario> scenarios;
    scenarios.push_back({{"p", "q"}, {{"p", "g"}, {"p", "q"}, {"q", "h"}}, "p", "missing: g (required by p)"});
    scenarios.push_back({{"p", "q"}, {{"p", "q"}, {"q", "h"}, {"p", "g"}}, "p", "missing: h (required by q)"});
    scenarios.push_back({{"a"}, {}, "z", "unknown: z"});
    scenarios.push_back({{"r", "m", "n"}, {{"r", "m"}, {"m", "n"}, {"n", "m"}}, "r", "cycle: m -> n -> m"});
    scenarios.push_back({{"x", "y", "z"}, {{"x", "y"}, {"y", "z"}, {"z", "x"}}, "y", "cycle: y -> z -> x -> y"});
    scenarios.push_back({{"x", "y", "z"}, {{"x", "y"}, {"y", "z"}, {"z", "x"}}, "x", "cycle: x -> y -> z -> x"});
    scenarios.push_back({{"s"}, {{"s", "s"}}, "s", "cycle: s -> s"});

    std::size_t at = 0;
    while(at < scenarios.size()){
        DepGraph g;
        for(const std::string& node : scenarios[at].nodes){
            g.add_node(node);
        }

        for(const std::vector<std::string>& edge : scenarios[at].edges){
            g.add_edge(edge[0], edge[1]);
        }

        std::vector<std::string> order;
        std::string error;

        CHECK(!g.order_from(scenarios[at].root, &order, &error));
        CHECK_EQ(error, scenarios[at].message);
        at++;
    }

    DepGraph g;
    for(const char* n : {"n", "w", "c", "u", "a"}){
        g.add_node(n);
    }

    g.add_edge("w", "n");
    g.add_edge("c", "n");
    g.add_edge("u", "w");
    g.add_edge("a", "u");
    g.add_edge("n", "a");
    CHECK_EQ(g.dependents("n"), (std::vector<std::string>{"c", "w", "u", "a"}));

    DepGraph lonely;
    lonely.add_node("s");
    lonely.add_edge("s", "x");
    CHECK_EQ(lonely.dependents("x"), (std::vector<std::string>{"s"}));
    CHECK(lonely.dependents("s").empty());
}

TEST(scoresandPostings) {
    std::vector<std::string> texts{"a b a", "B c", "c c c"};
    SkillIndex i;

    for(std::size_t id = 0; id < texts.size(); id++){
        i.add(id, texts[id]);
    }

    CHECK_EQ(i.word_count(), std::size_t{3});
    CHECK_EQ(*i.postings("a"), (std::vector<std::size_t>{0}));
    CHECK_EQ(*i.postings("c"), (std::vector<std::size_t>{1, 2}));
    CHECK(i.postings("d") == nullptr);

    CHECK(i.search("d", 5).empty());
    CHECK(i.search(" ", 5).empty());
    CHECK(i.search("b", 0).empty());
    CHECK_EQ(i.search("A a", 5), (std::vector<std::size_t>{0}));
    CHECK_EQ(i.search("b c", 5), (std::vector<std::size_t>{1, 0, 2}));
    CHECK_EQ(i.search("c b a", 2), (std::vector<std::size_t>{0, 1}));

    for(const char* q : {"d", " ", "b", "A a", "b c", "c b a"}){
        for(std::size_t k : {0u, 1u, 2u, 5u}){
            CHECK_EQ(i.search(q, k), linear_search(texts, q, k));
        }

    }


}

TEST(timeVsLinear) {

    std::vector<std::size_t> sizes{100, 1000, 5000};

    for(std::size_t n : sizes){
        std::uint64_t state = 5150 + n;
        std::vector<std::string> docs;
        SkillIndex i;
        for(std::size_t id = 0; id < n; id++){
            std::string text;
            for(int w = 0; w < 7; w++){
                text += "w" + std::to_string(randomNumber(state) % 420) + " ";
            }

            docs.push_back(text);
            i.add(id, text);

        }

        std::string query = "w5 w60 w111";
        int rounds = 60;
        std::vector<std::size_t> fromIndex;
        std::vector<std::size_t> fromScan;

        auto started = std::chrono::steady_clock::now();
        for(int r = 0; r < rounds; r++){
            fromIndex = i.search(query, 5);
        }

        double indexMicros = elapsedMs(started) * 1000.0 / rounds;

        started = std::chrono::steady_clock::now();
        for(int r = 0; r < rounds; r++){
            fromScan = linear_search(docs, query, 5);
        }


        double scanMicros = elapsedMs(started) * 1000.0 / rounds;

        std::cout << n << " docs: index " << indexMicros << " us, linear " << scanMicros << " us\n";
        CHECK_EQ(fromIndex, fromScan);
    }

}

int main(int argc, char** argv) { return mt::run_all(argc, argv); }
