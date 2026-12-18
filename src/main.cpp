#include <iostream>
#include <cassert>
#include "contact.h"
#include "dataset_loader.h"
#include "linked_list.h"
#include"sorted_array.h"

using namespace std;

int main()
{
    Contact a{1, 101, 600, 630};
    Contact b{2, 102, 615, 645};
    Contact c{3, 103, 630, 660};
    Contact d{4, 104, 700, 600};
    Contact e{5, 105, 600, 620};

    assert(valid(a));
    assert(!valid(d));

    assert(overlaps(a, b));
    assert(!overlaps(a, c));

    assert(sameKey(a, a));
    assert(!sameKey(a, e));

    cout << "All contact and overlap tests passed.\n";

    // Test small sample dataset
    Contact sample[5];

    if (!loadDataset("data/sample.csv", sample, 5))
    {
        cerr << "Sample loading failed.\n";
        return 1;
    }

    assert(sample[0].id == 1 && sample[4].id == 5);
    assert(overlaps(sample[0], sample[1]));

    cout << "5 sample records loaded successfully.\n";

    // Test large dataset
    const int n = 100000;

    Contact* records = new Contact[n];

    if (!loadDataset("data/contact_windows.csv", records, n))
    {
        cerr << "Large dataset loading failed.\n";

        delete[] records;

        return 1;
    }

    // Verify sequential request IDs
    for (int i = 0; i < n; i++)
    {
        assert(records[i].id == i + 1);
    }

    cout << n << " contact records loaded successfully.\n";

    cout << "First request ID: "
         << records[0].id << '\n';

    cout << "Last request ID: "
         << records[n - 1].id << '\n';

         // Large-scale linked list testing
{
    LinkedList largeList;

    if (!largeList.bulkLoad(records, n))
    {
        cerr << "Linked list bulk loading failed.\n";
        delete[] records;
        return 1;
    }

    assert(largeList.size() == n);

    assert(largeList.search(records[0]));
    assert(largeList.search(records[n - 1]));

    assert(largeList.conflict(records[0]));

    Contact emptyWindow{100001, 501, 3000000, 3000030};

    assert(!largeList.conflict(emptyWindow));

    cout << "Linked list contains "
         << largeList.size()
         << " records.\n";

    cout << "Large-scale linked list tests passed.\n";
}
    delete[] records;

    // Singly linked list correctness tests

LinkedList list;

assert(!list.conflict(b));

assert(list.insert(a));
assert(list.insert(c));
assert(list.insert(e));

assert(!list.insert(a));
assert(!list.insert(d));

assert(list.search(a));
assert(list.search(e));
assert(!list.search(b));

assert(list.conflict(b));

Contact freeSlot{6, 106, 660, 690};

assert(!list.conflict(freeSlot));

assert(list.cancel(c));
assert(!list.search(c));

assert(list.cancel(e));
assert(list.cancel(a));

assert(!list.cancel(a));
assert(!list.conflict(b));

cout << "All linked list tests passed.\n";

// Sorted dynamic array correctness tests
{
    SortedArray arr;

    assert(!arr.conflict(b));

    assert(arr.insert(c));
    assert(arr.insert(e));
    assert(arr.insert(a));

    assert(!arr.insert(a));
    assert(!arr.insert(d));

    assert(arr.search(a));
    assert(arr.search(e));
    assert(!arr.search(b));

    assert(arr.conflict(b));

    Contact freeSlot{6, 106, 660, 690};

    assert(!arr.conflict(freeSlot));

    // Test capacity expansion and nested intervals

    Contact longSlot{7, 107, 500, 800};
    Contact shortSlot{8, 108, 700, 710};
    Contact query{9, 109, 750, 760};

    assert(arr.insert(longSlot));
    assert(arr.insert(shortSlot));

    assert(arr.size() == 5);

    assert(arr.conflict(query));

    // Test prefix maximum recalculation

    assert(arr.cancel(longSlot));

    assert(!arr.conflict(query));

    assert(arr.cancel(shortSlot));
    assert(arr.cancel(c));

    assert(!arr.search(c));

    assert(arr.cancel(e));
    assert(arr.cancel(a));

    assert(!arr.cancel(a));

    assert(!arr.conflict(b));
    assert(arr.size() == 0);

    cout << "All sorted array tests passed.\n";
}
    return 0;
}
