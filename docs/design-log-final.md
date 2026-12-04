# Final Project Design Log
**Author:** <Anirudh Kopparthi> · **P2 code used:** <instructor reference> · **P3 code used:** <instructor reference>
**Tools used:** <GPT-6 for understanding compiler errors>

<!-- 700–1,000 words. An argument, not a diary: say what you decided, what
     you rejected, and what evidence backs it up. Paste the numbers your
     tests print. Delete these comments before submitting. -->

## 1. LRU cache: why get and put are O(1)
<!-- List every pointer change in (a) a get() hit on a middle node and
     (b) a put() that evicts. Then argue O(1). -->

Get and put are o(1) since using a hash means there is no need to search since using the hashing equation yields the bucket or a short chain. The cache is a doubly linked list. For example get() hits the middle node X that has a node W before it and Y after it. Node W next is linked to Y and Y prev is set to W. X next link is deleted and the prev link is empty. The X next is set to the head and the head prev is set to X. Then head is set to x. For put(), the tail X, is removed. W is the node before X and W next is set to empty and the tail is set to W. X prev and next are cleared and X value is removed from the hash table and X is deleted. The new node Y is then put at the front. Y prev is empty and Y next is set to the old head H then H prev is set to Y and the head is set to Y. Y value and Y is added to the hash table. Since get and put both handle one node and there is no searching or traversal involved, the number of operations stays constant which is why the time is O(1)


## 2. Heap and top_k
<!-- Why is top_k O(n log k)? One measurement against a full sort. -->

There is a min heap that contains a maximum of k values. Pop and push are o(log k) time because the height is at most log k. If the heap has less than k nodes then the input is pushed otherwise it is checked. If the input is not bigger than the root then it is skipped otherwise the root is popped and the new input is pushed in. Since pop and push are o(log k), for every item it could be either a pop or push, so it is o(n log k).

## 3. BST height
<!-- Your printed heights for ids 1..1000 inserted in order vs. shuffled.
     Why do sequential ids degenerate the tree, what does it do to find(),
     and what would fix it? -->

The heights inserted in order was 1000 and shuffled was 21. Since every new sequential id is larger than anything existing already it goes to the right of the node. This makes the tree look like a linked list since everything is on one side and not the other. Using an AVL would fix it and rotating after any additions. 

## 4. Three colors in DFS
<!-- Why gray and black must be different. Give a small graph where a
     visited/not-visited DFS would report a cycle that is not there. -->

Gray means it is on the current DFS path and black means the item is finished. If the DFS goes to a gray skill then that would be a cycle. 

## 5. Inverted index vs. linear scan
<!-- Your timing table at 100 / 1,000 / 5,000 documents, and what the trend
     shows. -->

| documents | index (ms/query) | linear (ms/query) |
|---|---|---|
| 100   | 0.0239 | 0.863 |
| 1,000 | 0.0719 | 8.31  |
| 5,000 | 0.244  | 44.2  |

The trend shows that when going from 100 to 1000, the linear took almost 10x more time, for a 10 times document increase and the index took around 3 times longer. For 1000 to 5000, another 5x increase, the linear took around 5 times longer, while the index took a little over 3 times longer.

## 6. Threat model
<!-- 3–5 sentences: what does the default policy chain defend against, and
     what does it NOT? (Hint: python3 is on the allowlist.) -->

It makes sure that only allowed programs run and asks before running programs like python3. It also sets the limit to 5 commands per minute. But once the program runs, it doesn't control what happens after. This means that python3 command once ran can do anything and run any code.

## 7. What I would design differently

I would probably have used an unordered map instead of a hash table for the LRU cache because making the hash table took much more time to do and is more prone to errors. 
