// Build this file separately from src/main.cpp. Run from the repository root.
#include <iostream>
#include "../src/dataset_loader.h"
#include "../src/sorted_array.h"

using namespace std;

// A plain scan is slow but easy to check by hand. All test queries are valid.
bool scanConflict(const Contact* records, int n, const Contact& query)
{
    for (int i = 0; i < n; i++)
        if (overlaps(records[i], query))
            return true;
    return false;
}

bool smallTests()
{
    // Try the four windows from our prefix maximum example in scrambled order.
    const Contact input[] = {
        {3, 103, 200, 250}, {1, 101, 100, 300},
        {4, 104, 400, 450}, {2, 102, 150, 180}
    };
    const Contact query{5, 105, 270, 290};
    const Contact gap{6, 106, 300, 400};
    SortedArray a;
    if (!a.bulkLoad(input, 4) || a.size() != 4)
        return false;
    if (a.bulkLoad(input, 4) || a.size() != 4)
        return false; // A second load must leave the original array intact.
    if (!a.conflict(query) || a.conflict(gap))
        return false;
    if (!a.cancel(input[1]) || a.conflict(query))
        return false;
    if (!a.insert(input[1]) || !a.conflict(query))
        return false;

    // Same start, different IDs are allowed. Same (start, id) is a duplicate.
    const Contact tied[] = {{9, 102, 50, 80}, {8, 103, 50, 60}};
    const Contact duplicate[] = {tied[0], input[0], {9, 104, 50, 90}};
    const Contact invalid[] = {input[0], {6, 106, 90, 90}};
    SortedArray b;
    if (b.bulkLoad(nullptr, 1) || b.bulkLoad(input, 0))
        return false;
    if (b.bulkLoad(invalid, 2) || b.bulkLoad(duplicate, 3) || b.size() != 0)
        return false;
    if (!b.bulkLoad(tied, 2) || !b.search(tied[0]) || !b.search(tied[1]))
        return false;
    SortedArray single;
    return single.bulkLoad(input, 1) && single.search(input[0])
        && single.cancel(input[0]) && single.size() == 0;
}

bool checkBatch(const Contact* records, int n)
{
    SortedArray a;
    if (!a.bulkLoad(records, n) || a.size() != n)
    {
        cerr << "Load or size check failed for N=" << n << '\n';
        return false;
    }

    // Our generator assigns sequential IDs. Sorting must leave the input alone.
    for (int i = 0; i < n; i++)
    {
        if (records[i].id != i + 1 || !a.search(records[i]))
        {
            cerr << "Input order or lookup failed at row " << i + 1 << '\n';
            return false;
        }
    }

    // Compare 256 independent time windows with the simple scan.
    for (int i = 0; i < 256; i++)
    {
        int start = (i * 104729) % 2628000;
        Contact q{n + 1, 1, start, start + 5 + i % 56};
        if (a.conflict(q) != scanConflict(records, n, q))
        {
            cerr << "Conflict mismatch for [" << q.start << ", " << q.end << ")\n";
            return false;
        }
    }

    // Our generated windows end before minute 3,000,000.
    // Inserting this extra record also tests expansion after bulk loading.
    Contact extra{n + 1, 1, 3000000, 3000030};
    if (a.conflict(extra) || a.insert(records[0]) || !a.insert(extra)
        || !a.conflict(extra) || !a.cancel(extra) || a.conflict(extra)
        || a.size() != n)
    {
        cerr << "Update check failed for N=" << n << '\n';
        return false;
    }
    cout << "PASS N=" << n << " | all keys found | 256 conflict checks matched\n";
    return true;
}

int main()
{
    if (!smallTests())
    {
        cerr << "Small array tests failed. Check duplicates and prefix updates.\n";
        return 1;
    }
    cout << "PASS small array tests\n";

    const int sizes[] = {10000, 25000, 50000, 100000};
    const int total = 100000;
    Contact* records = new Contact[total];
    if (!loadDataset("data/contact_windows.csv", records, total))
    {
        cerr << "Cannot read 100000 records. Check the CSV and working directory.\n";
        delete[] records;
        return 1;
    }
    for (int n : sizes)
    {
        if (!checkBatch(records, n))
        {
            delete[] records;
            return 1;
        }
    }
    delete[] records;
    cout << "All sorted array bulk-load tests passed.\n";
    return 0;
}
