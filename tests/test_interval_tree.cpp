#include <iostream>
#include <cstdlib>
#include <random>
#include "../src/dataset_loader.h"
#include "../src/interval_tree.h"

using namespace std;

// Independent of assert(), so these checks also run in an optimized build.
void require(bool passed, const char* message)
{
    if (!passed)
    {
        cerr << "FAIL: " << message << '\n';
        exit(1);
    }
}

bool scanConflict(const Contact* records, const bool* active,
                  int n, const Contact& q)
{
    for (int i = 0; i < n; i++)
        if ((!active || active[i]) && overlaps(records[i], q))
            return true;
    return false;
}

void testRotations()
{
    const int orders[4][3] = {
        {30, 20, 10}, // LL
        {10, 20, 30}, // RR
        {30, 10, 20}, // LR
        {10, 30, 20}  // RL
    };
    const char* names[] = {"LL", "RR", "LR", "RL"};
    for (int k = 0; k < 4; k++)
    {
        IntervalTree tree;
        for (int i = 0; i < 3; i++)
        {
            int start = orders[k][i];
            require(tree.insert(Contact{start, 1, start, start + 5}),
                    "rotation example insertion");
            require(tree.checkInvariants(), "rotation example invariants");
        }
        Contact newRoot{};
        require(tree.rootContact(newRoot) && newRoot.start == 20,
                "root should be 20");
        require(tree.treeHeight() == 2 && tree.rootMaxEnd() == 35,
                "rotation should update metadata");
        require(tree.rotations() == (k < 2 ? 1 : 2),
                "incorrect rotation count");
        cout << "PASS " << names[k] << " | root=20 | rotations="
             << tree.rotations() << '\n';
    }
}

void testIntervals()
{
    IntervalTree tree;
    Contact a{1, 101, 100, 300};
    Contact b{2, 102, 150, 180};
    Contact c{3, 103, 200, 250};
    Contact d{4, 104, 400, 450};
    Contact e{5, 105, 200, 210}; // Same start as c, different ID.
    Contact q{6, 106, 270, 290};
    Contact gap{7, 107, 300, 400};
    Contact invalid{8, 108, 600, 600};

    require(tree.size() == 0 && !tree.search(a) && !tree.cancel(a)
            && !tree.conflict(q) && tree.checkInvariants(), "empty tree");

    require(tree.insert(a) && tree.insert(b) && tree.insert(c)
            && tree.insert(d) && tree.insert(e), "contact insertions");
    require(tree.size() == 5 && tree.checkInvariants(), "insert metadata");
    require(!tree.insert(a) && !tree.insert(invalid)
            && !tree.conflict(invalid), "duplicate and invalid rejection");
    require(tree.search(c) && tree.search(e), "equal start, different IDs");
    require(tree.conflict(q) && !tree.conflict(gap),
            "nested interval and exact boundaries");

    require(tree.cancel(a) && !tree.search(a) && !tree.conflict(q)
            && tree.checkInvariants(), "maxEnd after longest interval deletion");
    require(tree.insert(a) && tree.conflict(q), "restore deleted interval");
    require(tree.cancel(d) && tree.rootMaxEnd() == 300
            && tree.checkInvariants(), "reduce subtree maximum");

    require(tree.cancel(a) && tree.cancel(b) && tree.cancel(c)
            && tree.cancel(e), "cancel remaining nodes");
    require(tree.size() == 0 && tree.treeHeight() == 0
            && tree.rootMaxEnd() == -1 && tree.checkInvariants(),
            "delete to empty");

    Contact duplicate[] = {a, b, {1, 109, 100, 310}};
    Contact bad[] = {a, invalid};
    require(!tree.bulkLoad(nullptr, 1) && !tree.bulkLoad(&a, 0)
            && !tree.bulkLoad(bad, 2) && !tree.bulkLoad(duplicate, 3),
            "bulk load rejects malformed input or duplicate keys");
    require(tree.size() == 0 && !tree.search(a) && tree.checkInvariants(),
            "failed batch leaves empty tree");
    require(tree.bulkLoad(&a, 1) && !tree.bulkLoad(&b, 1)
            && tree.size() == 1 && tree.search(a), "bulk-load precondition");
    cout << "PASS interval boundaries, duplicate keys and failed batches\n";
}

void testDeletion()
{
    // Force deletion of the root with two children.
    // The successor has the greatest end time in this tree.
    Contact items[] = {
        {1, 101, 40, 45}, {2, 102, 20, 30}, {3, 103, 60, 70},
        {4, 104, 10, 15}, {5, 105, 30, 35}, {6, 106, 50, 1000},
        {7, 107, 70, 80}
    };
    IntervalTree tree;
    require(tree.bulkLoad(items, 7) && tree.rootMaxEnd() == 1000,
            "deletion setup");
    Contact root{};
    require(tree.rootContact(root) && root.start == 40, "initial root");
    require(tree.cancel(root) && tree.size() == 6 && !tree.search(root),
            "delete root with two children");
    require(tree.rootContact(root) && root.start == 50
            && root.end == 1000 && tree.rootMaxEnd() == 1000,
            "copy complete successor record");
    require(tree.checkInvariants(), "after successor replacement");
    require(tree.cancel(items[5]) && tree.rootMaxEnd() == 80
            && tree.checkInvariants(), "remove the new longest interval");
    // This also exercises rebalancing with a child balance factor of zero.
    Contact x[] = {{1, 1, 4, 5}, {2, 1, 2, 3}, {3, 1, 5, 6},
                   {4, 1, 1, 2}, {5, 1, 3, 4}};
    IntervalTree other;
    require(other.bulkLoad(x, 5) && other.cancel(x[2])
            && other.checkInvariants(), "deletion rotation");
    require(other.rotations() == 1, "deletion should require one rotation");
    cout << "PASS root deletion, successor replacement and rebalancing\n";
}

void testOrderedInput()
{
    const int n = 5000;
    for (int order = 0; order < 3; order++)
    {
        IntervalTree tree;
        for (int i = 0; i < n; i++)
        {
            int start = order == 0 ? i : (order == 1 ? n - i : 100);
            require(tree.insert(Contact{i + 1, 1, start, start + 10}),
                    "ordered insert");
        }
        require(tree.size() == n && tree.checkInvariants(),
                "ordered input stays balanced");
        require(tree.treeHeight() <= 20, "height must remain small");
        for (int i = 0; i < n; i++)
        {
            int start = order == 0 ? i : (order == 1 ? n - i : 100);
            require(tree.cancel(Contact{i + 1, 1, start, start + 10}),
                    "ordered cancellation");
            if (i % 127 == 0)
                require(tree.checkInvariants(), "ordered cancellation metadata");
        }
        require(tree.size() == 0 && tree.checkInvariants(), "ordered delete all");
    }
    cout << "PASS ascending, descending and identical-start workloads\n";
}

void testMixedOperations()
{
    const int n = 128;
    Contact pool[n];
    bool active[n] = {};
    IntervalTree tree;
    mt19937 rng(1729);
    for (int i = 0; i < n; i++)
    {
        int start = static_cast<int>(rng() % 400);
        pool[i] = Contact{i + 1, 101, start,
                          start + 1 + static_cast<int>(rng() % 90)};
    }

    int count = 0;
    for (int step = 0; step < 10000; step++)
    {
        int index = static_cast<int>(rng() % n);
        int op = static_cast<int>(rng() % 4);
        if (op == 0)
        {
            require(tree.insert(pool[index]) == !active[index], "mixed insert");
            if (!active[index])
            {
                active[index] = true;
                count++;
            }
        }
        else if (op == 1)
        {
            require(tree.cancel(pool[index]) == active[index], "mixed cancel");
            if (active[index])
            {
                active[index] = false;
                count--;
            }
        }
        else if (op == 2)
        {
            require(tree.search(pool[index]) == active[index], "mixed search");
        }
        else
        {
            int s = static_cast<int>(rng() % 500);
            Contact q{9999, 101, s, s + 1 + static_cast<int>(rng() % 60)};
            require(tree.conflict(q) == scanConflict(pool, active, n, q),
                    "mixed conflict");
        }
        require(tree.size() == count && tree.checkInvariants(),
                "mixed operation invariants");
    }
    cout << "PASS 10000 mixed correctness operations\n";
}

void checkBatch(const Contact* records, int n)
{
    IntervalTree tree;
    require(tree.bulkLoad(records, n), "full batch load");
    require(tree.size() == n && tree.checkInvariants(), "full batch invariants");
    int height = tree.treeHeight();
    long long buildRotations = tree.rotations();

    for (int i = 0; i < n; i++)
        require(records[i].id == i + 1 && tree.search(records[i]),
                "full batch exact lookup");

    for (int i = 0; i < 256; i++)
    {
        int s = (i * 104729) % 2628000;
        Contact q{n + 1, 101, s, s + 5 + i % 56};
        require(tree.conflict(q) == scanConflict(records, nullptr, n, q),
                "batch conflict differs from scan");
    }

    // Change exactly 128 distributed records, then check the resulting tree.
    const int changes = 128;
    bool* active = new bool[n];
    for (int i = 0; i < n; i++)
        active[i] = true;
    for (int i = 0; i < changes; i++)
    {
        int index = i * n / changes;
        require(tree.cancel(records[index]) && !tree.search(records[index]),
                "batch cancellation");
        active[index] = false;
    }
    require(tree.size() == n - changes && tree.checkInvariants(),
            "batch cancellation metadata");

    for (int i = 0; i < 256; i++)
    {
        int s = (i * 104729) % 2628000;
        Contact q{n + 1, 101, s, s + 5 + i % 56};
        require(tree.conflict(q) == scanConflict(records, active, n, q),
                "batch conflict after deletion differs from scan");
    }

    for (int i = 0; i < changes; i++)
        require(tree.insert(records[i * n / changes]), "restore batch record");
    delete[] active;

    Contact extra{n + 1, 101, 3000000, 3000030};
    require(!tree.conflict(extra) && !tree.insert(records[0])
            && tree.insert(extra) && tree.conflict(extra)
            && tree.cancel(extra) && !tree.conflict(extra),
            "batch extra insertion and cancellation");
    require(tree.size() == n && tree.checkInvariants(), "restored batch");
    for (int i = 0; i < n; i++)
        require(tree.search(records[i]), "restored key lookup");

    cout << "PASS N=" << n << " | height=" << height
         << " | build rotations=" << buildRotations
         << " | all keys verified | 512 conflict checks matched\n";
}

int main()
{
    testRotations();
    testIntervals();
    testDeletion();
    testOrderedInput();
    testMixedOperations();

    const int sizes[] = {10000, 25000, 50000, 100000};
    Contact* records = new Contact[100000];
    require(loadDataset("data/contact_windows.csv", records, 100000),
            "read 100000 records from data/contact_windows.csv");
    for (int n : sizes)
        checkBatch(records, n);
    delete[] records;

    cout << "All AVL interval tree tests passed.\n";
    return 0;
}
