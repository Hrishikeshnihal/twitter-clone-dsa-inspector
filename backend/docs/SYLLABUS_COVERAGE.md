# College Data Structures Exhibition — Syllabus Coverage Matrix

**Institution:** Zeal College of Engineering and Research, Pune  
**Project:** Twitter (X) Clone — C++17 Data Structures Engine (`backend/`)

---

## Unit I — Introduction to Data Structures and Arrays

| Topic | Twitter Feature | Source File | Implementation Summary | Time Complexity | Space | Live / Comparison |
| :--- | :--- | :--- | :--- | :--- | :--- | :--- |
| 1D Dynamic Array | Sorted user directory cache, temporary tweet arrays | `include/structures/arrays/dynamic_array.hpp` | Contiguous heap array (`new[]`/`delete[]`) with capacity doubling and bounds checks | Access O(1), Push amortized O(1), Insert/Delete O(n) | O(n) | Live |
| 2D Static Array | Weekly engagement analytics (`7 days x 24 hours`) | `include/structures/arrays/engagement_matrix.hpp` | Compile-time row-major matrix `counts_[7][24]` recording real likes, tweets, replies | Record/Query O(1) | O(1) fixed | Live |

**Static vs Dynamic Memory Allocation:** `EngagementMatrix` uses fixed compile-time 2D storage (`7 * 24` cells) because a week always has 7 days and 24 hours. `DynamicArray` allocates heap memory dynamically and doubles capacity as users or tweets grow.

---

## Unit II — Searching, Sorting and Hashing

| Topic | Twitter Feature | Source File | Implementation Summary | Time Complexity | Space | Live / Comparison |
| :--- | :--- | :--- | :--- | :--- | :--- | :--- |
| Linear Search | Tweet body keyword search | `include/algorithms/searching/search_algorithms.hpp` | Sequential scan over `DynamicArray<TweetRecord>` | O(n) | O(1) | Live |
| Binary Search | Exact handle lookup on sorted users | `include/algorithms/searching/search_algorithms.hpp` | Halving search over `sorted_users_` (verifies sortedness first) | O(log n) | O(1) | Live |
| Merge Sort | Chronological timeline ordering | `include/algorithms/sorting/sort_algorithms.hpp` | Divide-and-conquer stable sort | Best/Avg/Worst O(n log n) | O(n) | Live |
| Quick Sort | Engagement-based tweet ranking | `include/algorithms/sorting/sort_algorithms.hpp` | Median-of-three Lomuto partition | Avg O(n log n), Worst O(n²) | O(log n) | Live |
| Insertion Sort | Small/nearly sorted recommendation lists | `include/algorithms/sorting/sort_algorithms.hpp` | Shifts elements into sorted prefix | Best O(n), Avg/Worst O(n²) | O(1) | Live |
| Bubble & Selection Sort | Exhibition sorting comparison module | `include/algorithms/sorting/sort_algorithms.hpp` | Identical-dataset comparison recording comparisons, swaps, moves, ns | O(n²) | O(1) | Comparison |
| Hash Table (Chaining) | User ID/handle, tweet node lookup, unique likes/bookmarks/follows, hashtags | `include/structures/hashing/hash_table_chaining.hpp` | FNV-1a hash, linked buckets, auto-rehash at load > 0.75 | Avg O(1), Worst O(n) | O(n + b) | Live |
| Hash Table (Linear Probing) | Educational collision comparison | `include/structures/hashing/hash_table_linear_probing.hpp` | Open addressing with `Empty`/`Occupied`/`Deleted` tombstones | Avg O(1), Worst O(n) | O(c) | Comparison |

---

## Unit III — Stacks

| Topic | Twitter Feature | Source File | Implementation Summary | Time Complexity | Space |
| :--- | :--- | :--- | :--- | :--- | :--- |
| Linked Stack | Per-user Undo Deleted Tweet stack | `include/structures/stacks/linked_stack.hpp` | Separate `LinkedStack` per user; pushes deleted tweet + hashtags, pops to restore | Push/Pop/Peek O(1) | O(n) |
| Array Stack | Bounded navigation history | `include/structures/stacks/array_stack.hpp` | Fixed-capacity stack with explicit overflow & underflow exceptions | Push/Pop/Peek O(1) | O(c) |

*Omitted Topic:* Expression conversion / postfix evaluation is omitted because a microblogging engine has no arithmetic expression parser.

---

## Unit IV — Linked Lists

| Topic | Twitter Feature | Source File | Implementation Summary | Time Complexity | Space |
| :--- | :--- | :--- | :--- | :--- | :--- |
| Doubly Linked List | Main tweet timeline | `include/structures/linked_lists/doubly_linked_list.hpp` | `insert_head` O(1), `remove_node(Node*)` O(1) via hash index, forward/reverse traversal | Insert/Delete O(1), Search O(n) | O(n) |
| Singly Linked List | Tweet replies, follower/following lists, notifications, DM history | `include/structures/linked_lists/singly_linked_list.hpp` | Supports insert, remove, search, insertion sort, O(1) concatenate | Insert front/back O(1), Search/Delete O(n) | O(n) |
| Circular Linked List | Cycling recommended accounts | `include/structures/linked_lists/circular_linked_list.hpp` | `rotate_next()` advances cursor around ring safely (handles empty & 1-node) | Rotate/Insert O(1) | O(n) |

---

## Unit V — Queues

| Topic | Twitter Feature | Source File | Implementation Summary | Time Complexity | Space |
| :--- | :--- | :--- | :--- | :--- | :--- |
| Linear Queue | Pending notification processing | `include/structures/queues/linear_queue.hpp` | Array-based FIFO queue with prefix compaction | Enqueue/Dequeue O(1) amortized | O(c) |
| Circular Queue | Live DSA instrumentation trace buffer | `include/structures/queues/circular_queue.hpp` | Fixed-capacity ring buffer with `OverwriteOldest` policy | Enqueue/Dequeue O(1) | O(c) |
| Priority Queue (Sorted Array) | Trending hashtags & For You feed | `include/structures/queues/priority_queue.hpp` | Manually sorted `DynamicArray` (no binary heap), deterministic tie-breaking | Enqueue O(n), DequeueTop O(1) | O(n) |
| Deque | Recent search history | `include/structures/queues/deque.hpp` | Doubly-linked deque pushing newest to front and evicting oldest from back | Push/Pop both ends O(1) | O(n) |
| Linked Queue | Pending DM delivery queue | `include/structures/queues/linked_queue.hpp` | Decoupled FIFO delivery queue before committing to conversation history | Enqueue/Dequeue O(1) | O(n) |

---

## Unit VI — Trees

| Topic | Twitter Feature | Source File | Implementation Summary | Time Complexity | Space |
| :--- | :--- | :--- | :--- | :--- | :--- |
| Linked Binary Search Tree | Alphabetical user directory & username prefix suggestions | `include/structures/trees/binary_search_tree.hpp` | Recursive insert, search, 3-case delete, inorder/preorder/postorder, range prefix search | O(h) average, O(n) worst-case skewed | O(n) |
| Array Binary Tree | Educational sequential tree representation | `include/structures/trees/array_binary_tree.hpp` | Level-order array (`2i+1`, `2i+2`) with inorder/preorder/postorder | Insert O(1) amortized, Traversals O(n) | O(n) |

**BST Complexity Note:** Ordinary BST operations take `O(h)` where `h` is tree height. Balanced shapes yield `O(log n)`, while skewed insertion order degrades to `O(n)`.
