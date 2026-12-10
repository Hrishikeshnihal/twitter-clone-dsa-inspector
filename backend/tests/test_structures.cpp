#include "structures/arrays/dynamic_array.hpp"
#include "structures/arrays/engagement_matrix.hpp"
#include "structures/hashing/hash_table_chaining.hpp"
#include "structures/hashing/hash_table_linear_probing.hpp"
#include "structures/linked_lists/circular_linked_list.hpp"
#include "structures/linked_lists/doubly_linked_list.hpp"
#include "structures/linked_lists/singly_linked_list.hpp"
#include "structures/queues/circular_queue.hpp"
#include "structures/queues/deque.hpp"
#include "structures/queues/linear_queue.hpp"
#include "structures/queues/linked_queue.hpp"
#include "structures/queues/priority_queue.hpp"
#include "structures/stacks/array_stack.hpp"
#include "structures/stacks/linked_stack.hpp"
#include "structures/trees/array_binary_tree.hpp"
#include "structures/trees/binary_search_tree.hpp"

#include <cstdlib>
#define CHECK(expr) do { if (!(expr)) { std::cerr << "CHECK FAILED: " << #expr << " at " << __FILE__ << ":" << __LINE__ << "\n"; std::exit(1); } } while (false)

#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

using namespace xclone::dsa;

namespace {

void test_arrays() {
    DynamicArray<int> arr(2);
    CHECK(arr.empty());
    bool threw = false;
    try {
        (void)arr.at(0);
    } catch (const std::out_of_range&) {
        threw = true;
    }
    CHECK(threw);

    arr.push_back(10);
    arr.push_back(20);
    arr.push_back(30);  // triggers resize
    CHECK(arr.capacity() >= 4);
    arr.insert_at(1, 15);
    CHECK(arr[0] == 10 && arr[1] == 15 && arr[2] == 20 && arr[3] == 30);
    arr.remove_at(2);
    CHECK(arr.size() == 3 && arr[2] == 30);

    EngagementMatrix mat;
    mat.record(0, 12, 3);
    mat.record(6, 23, 5);
    CHECK(mat.get(0, 12) == 3);
    CHECK(mat.total_for_day(0) == 3);
    CHECK(mat.total_all() == 8);
}

void test_hashing() {
    // Separate chaining with forced collisions (small initial bucket count)
    HashTableChaining<std::string, int> chain(2);
    HashStats cstats;
    CHECK(chain.insert_unique("alpha", 1, &cstats));
    CHECK(!chain.insert_unique("alpha", 99, &cstats));
    CHECK(chain.insert_or_assign("beta", 2, &cstats));
    CHECK(chain.insert_or_assign("gamma", 3, &cstats));
    CHECK(chain.insert_or_assign("delta", 4, &cstats));  // triggers rehash
    CHECK(chain.bucket_count() >= 4);
    CHECK(*chain.find("gamma") == 3);
    CHECK(chain.remove("beta"));
    CHECK(!chain.contains("beta"));

    // Linear probing + deletion markers (tombstones)
    HashTableLinearProbing<int64_t, std::string> lp(4);
    HashStats lpstats;
    // Keys 1, 5, 9 all collide mod 4
    lp.insert_or_assign(1, "one", &lpstats);
    lp.insert_or_assign(5, "five", &lpstats);
    lp.insert_or_assign(9, "nine", &lpstats);
    CHECK(lp.remove(5));
    CHECK(lp.tombstones() == 1);
    CHECK(lp.find(9) != nullptr && *lp.find(9) == "nine");  // probe chain intact past tombstone
    CHECK(lp.find(5) == nullptr);
}

void test_stacks() {
    ArrayStack<int> as(2);
    bool underflow = false;
    try {
        (void)as.pop();
    } catch (const std::underflow_error&) {
        underflow = true;
    }
    CHECK(underflow);

    as.push(1);
    as.push(2);
    CHECK(as.full());
    bool overflow = false;
    try {
        as.push(3);
    } catch (const std::overflow_error&) {
        overflow = true;
    }
    CHECK(overflow);
    CHECK(as.peek() == 2);
    CHECK(as.pop() == 2 && as.pop() == 1 && as.empty());

    LinkedStack<std::string> ls;
    ls.push("a");
    ls.push("b");
    CHECK(ls.size() == 2 && ls.peek() == "b");
    CHECK(ls.pop() == "b" && ls.pop() == "a" && ls.empty());
}

void test_linked_lists() {
    SinglyLinkedList<int> s1;
    s1.push_back(3);
    s1.push_front(1);
    s1.push_back(2);
    s1.sort([](int a, int b) { return a < b; });
    std::vector<int> vals;
    s1.traverse([&](int v) { vals.push_back(v); });
    CHECK((vals == std::vector<int>{1, 2, 3}));

    SinglyLinkedList<int> s2;
    s2.push_back(4);
    s1.concatenate(s2);
    CHECK(s1.size() == 4 && s2.empty());

    DoublyLinkedList<int> dll;
    auto* n1 = dll.insert_head(1);
    auto* n2 = dll.insert_head(2);
    auto* n0 = dll.insert_tail(0);
    CHECK(dll.head() == n2 && dll.tail() == n0 && dll.size() == 3);
    CHECK(dll.remove_node(n1));  // middle removal
    CHECK(n2->next == n0 && n0->prev == n2 && dll.size() == 2);
    CHECK(dll.remove_node(n2));  // head removal
    CHECK(dll.head() == n0 && n0->prev == nullptr);
    CHECK(dll.remove_node(n0));  // last node removal
    CHECK(dll.empty() && dll.head() == nullptr && dll.tail() == nullptr);

    CircularLinkedList<int> cll;
    cll.insert(10);
    CHECK(cll.rotate_next() == 10);  // single-node rotation
    cll.insert(20);
    cll.insert(30);
    CHECK(cll.rotate_next() == 10);
    CHECK(cll.rotate_next() == 20);
    CHECK(cll.rotate_next() == 30);
    CHECK(cll.rotate_next() == 10);  // wraps around
    CHECK(cll.remove_if([](int x) { return x == 20; }));
    CHECK(cll.size() == 2);
}

void test_queues() {
    LinearQueue<int> lq(3);
    lq.enqueue(1);
    lq.enqueue(2);
    CHECK(lq.dequeue() == 1);
    lq.enqueue(3);
    lq.enqueue(4);  // compacts freed prefix
    CHECK(lq.size() == 3 && lq.peek() == 2);

    CircularQueue<int> cq(3, CircularQueue<int>::FullPolicy::OverwriteOldest);
    CHECK(!cq.enqueue(1));
    CHECK(!cq.enqueue(2));
    CHECK(!cq.enqueue(3));
    CHECK(cq.enqueue(4));  // overwrites 1
    CHECK((cq.snapshot() == std::vector<int>{2, 3, 4}));

    Deque<std::string> dq;
    dq.push_front("b");
    dq.push_front("a");
    dq.push_back("c");
    CHECK(dq.peek_front() == "a" && dq.peek_back() == "c");
    CHECK(dq.pop_front() == "a" && dq.pop_back() == "c" && dq.size() == 1);

    LinkedQueue<int> lnq;
    lnq.enqueue(100);
    lnq.enqueue(200);
    CHECK(lnq.dequeue() == 100 && lnq.peek() == 200 && lnq.size() == 1);

    SortedPriorityQueue<int, std::less<int>> pq;
    pq.enqueue(15);
    pq.enqueue(5);
    pq.enqueue(42);
    pq.enqueue(15);
    CHECK(pq.dequeue_top() == 42);
    CHECK(pq.dequeue_top() == 15);
    CHECK(pq.dequeue_top() == 15);
    CHECK(pq.dequeue_top() == 5);
    CHECK(pq.empty());
}

void test_trees() {
    BinarySearchTree<std::string, int> bst;
    CHECK(bst.empty() && bst.height() == 0);
    bst.insert("charlie", 3);
    bst.insert("alice", 1);
    bst.insert("bob", 2);
    bst.insert("eve", 5);
    bst.insert("dave", 4);
    CHECK(bst.node_count() == 5);
    CHECK(bst.search("bob") != nullptr && *bst.search("bob") == 2);

    std::vector<std::string> in, pre, post;
    bst.inorder([&](const std::string& k, int) { in.push_back(k); });
    bst.preorder([&](const std::string& k, int) { pre.push_back(k); });
    bst.postorder([&](const std::string& k, int) { post.push_back(k); });
    CHECK((in == std::vector<std::string>{"alice", "bob", "charlie", "dave", "eve"}));
    CHECK(pre.front() == "charlie");
    CHECK(post.back() == "charlie");

    // Delete leaf ("bob"), 1-child ("eve"), 2-children ("charlie")
    CHECK(bst.remove("bob"));
    CHECK(bst.remove("eve"));
    CHECK(bst.remove("charlie"));
    CHECK(bst.node_count() == 2);
    CHECK(bst.search("charlie") == nullptr);

    ArrayBinaryTree<int> abt;
    for (int i = 1; i <= 7; ++i) abt.insert_level_order(i);
    CHECK((abt.inorder() == std::vector<int>{4, 2, 5, 1, 6, 3, 7}));
    CHECK((abt.preorder() == std::vector<int>{1, 2, 4, 5, 3, 6, 7}));
    CHECK((abt.postorder() == std::vector<int>{4, 5, 2, 6, 7, 3, 1}));
}

}  // namespace

int main() {
    test_arrays();
    test_hashing();
    test_stacks();
    test_linked_lists();
    test_queues();
    test_trees();
    std::cout << "All Unit I-VI Data Structure tests passed!\n";
    return 0;
}
