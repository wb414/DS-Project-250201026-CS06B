#include <iostream>
#include <string>
#include <sstream>
#include <limits>
#include <memory>
#include <new>
#include <cstdlib>
#include "contact.h"
#include "dataset_loader.h"
#include "linked_list.h"
#include "sorted_array.h"
#include "interval_tree.h"

using namespace std;

const int MAX_INT = numeric_limits<int>::max();

// Read and validate a whole input line. Return false on end-of-input.
bool readInt(const char* prompt, int& value, int minimum, int maximum)
{
    string line;
    while (true)
    {
        cout << prompt;
        if (!getline(cin, line))
            return false;

        istringstream input(line);
        int number;
        char extra;
        if ((input >> number) && !(input >> extra)
            && number >= minimum && number <= maximum)
        {
            value = number;
            return true;
        }

        cout << "Enter a whole number from " << minimum
             << " to " << maximum << ".\n";
    }
}

bool readKey(Contact& key)
{
    // Search and cancellation identify a contact by (start, id).
    return readInt("Request ID: ", key.id, 1, MAX_INT)
        && readInt("Start minute: ", key.start, 0, MAX_INT - 1);
}

bool readInterval(Contact& c)
{
    return readInt("Start minute: ", c.start, 0, MAX_INT - 1)
        && readInt("End minute:   ", c.end, c.start + 1, MAX_INT);
}

bool readContact(Contact& c)
{
    return readInt("Request ID:   ", c.id, 1, MAX_INT)
        && readInt("Satellite ID: ", c.satelliteId, 1, MAX_INT)
        && readInterval(c);
}

// Read the same verified CSV prefix for each structure.
// n == 0 is an empty session for small manual demonstrations.
template <typename Structure>
bool loadSession(Structure& store, const string& path, int n)
{
    if (n == 0)
        return true;

    // This RAII pointer owns only the temporary CSV input array.
    unique_ptr<Contact[]> records(new Contact[n]);
    if (!loadDataset(path, records.get(), n))
    {
        cerr << "Unable to read " << n << " records from " << path << ".\n";
        cerr << "Check the file and run the program from the repository root.\n";
        return false;
    }

    // Our sample and generated files have sequential, unique request IDs.
    // This also establishes the linked list's trusted bulk-load precondition.
    for (int i = 0; i < n; i++)
    {
        if (records[i].id != i + 1)
        {
            cerr << "Expected sequential request IDs beginning at 1.\n";
            return false;
        }
    }

    return store.bulkLoad(records.get(), n);
}

// All three structures already implement these same six public operations.
// A template lets a single menu work with any of them.
template <typename Structure>
void runSession(const char* name, const string& path, int n)
{
    Structure store;
    if (!loadSession(store, path, n))
        return;

    cout << "\n" << name << " | Loaded " << store.size() << " records.\n";
    cout << "Time values are minutes. Intervals include the start and exclude the end.\n";
    cout << "Records are submitted requests. Overlaps are allowed in the dataset.\n";

    while (true)
    {
        cout << "\n----------------------------------------------------\n";
        cout << name << "\n";
        cout << "----------------------------------------------------\n";
        cout << "1. Insert contact request\n"
             << "2. Find contact request by start and ID\n"
             << "3. Check for interval conflict\n"
             << "4. Cancel contact request\n"
             << "5. Show number of records\n"
             << "0. Close session and return to main menu\n";

        int choice;
        if (!readInt("Choice: ", choice, 0, 5))
            return;

        if (choice == 0)
        {
            cout << "Session closed. Changes were only in memory.\n";
            return;
        }

        if (choice == 1)
        {
            Contact c{};
            if (!readContact(c))
                return;

            // A conflict warning is useful for interactive demonstrations.
            // Storage still accepts overlapping submitted requests.
            bool hadConflict = store.conflict(c);
            if (!store.insert(c))
                cout << "Request rejected. That key already exists.\n";
            else
            {
                cout << "Request stored.\n";
                if (hadConflict)
                    cout << "Warning: The request overlaps an existing window.\n";
                else
                    cout << "The requested interval had no existing overlap.\n";
            }
        }
        else if (choice == 2 || choice == 4)
        {
            Contact key{};
            if (!readKey(key))
                return;

            if (choice == 2)
            {
                if (store.search(key))
                    cout << "Request found.\n";
                else
                    cout << "Request not found.\n";
            }
            else
            {
                if (store.cancel(key))
                    cout << "Request cancelled.\n";
                else
                    cout << "Request not found.\n";
            }
        }
        else if (choice == 3)
        {
            Contact q{};
            if (!readInterval(q))
                return;

            cout << "Window [" << q.start << ", " << q.end << ")\n";
            if (store.conflict(q))
                cout << "CONFLICT DETECTED: At least one stored window overlaps.\n";
            else
                cout << "NO CONFLICT: No stored window overlaps.\n";
        }
        else
        {
            cout << "Stored records: " << store.size() << '\n';
        }
    }
}

int main()
{
    cout << "\n====================================================\n";
    cout << "                      ORBITSLOT\n";
    cout << "        Ground-Station Contact Window Engine\n";
    cout << "====================================================\n";

    const char* names[] = {
        "Singly Linked List",
        "Sorted Dynamic Array",
        "AVL-Based Interval Tree"
    };
    const int sizes[] = {5, 10000, 25000, 50000, 100000, 0};

    while (true)
    {
        cout << "\nSELECT DATA STRUCTURE\n";
        for (int i = 0; i < 3; i++)
            cout << i + 1 << ". " << names[i] << '\n';
        cout << "4. Run comparative benchmark (all structures)\n";
        cout << "0. Exit\n";

        int structure;
        if (!readInt("Choice: ", structure, 0, 4) || structure == 0)
            break;

        if (structure == 4)
        {
            cout << "Launching separate benchmark process...\n" << flush;
#ifdef _WIN32
            int status = system(".\\orbit_benchmark.exe");
#else
            int status = system("./orbit_benchmark.exe");
#endif
            if (status != 0)
                cerr << "Benchmark failed. Compile orbit_benchmark.exe and check the dataset.\n";
            continue;
        }

        cout << "\nSELECT DATASET\n"
             << "1. Sample (5 records)\n"
             << "2. 10,000 records\n"
             << "3. 25,000 records\n"
             << "4. 50,000 records\n"
             << "5. 100,000 records\n"
             << "6. Empty structure (manual demonstration)\n"
             << "0. Back\n";

        int dataset;
        if (!readInt("Choice: ", dataset, 0, 6))
            break;
        if (dataset == 0)
            continue;

        int n = sizes[dataset - 1];
        string path = dataset == 1 ? "data/sample.csv" : "data/contact_windows.csv";

        try
        {
            if (structure == 1)
                runSession<LinkedList>(names[0], path, n);
            else if (structure == 2)
                runSession<SortedArray>(names[1], path, n);
            else
                runSession<IntervalTree>(names[2], path, n);
        }
        catch (const bad_alloc&)
        {
            cerr << "Insufficient memory. Select a smaller dataset.\n";
        }

        if (!cin)
            break;
    }

    cout << "\nOrbitSlot closed.\n";
    return 0;
}
