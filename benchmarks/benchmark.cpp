#include <iostream>
#include <fstream>
#include <iomanip>
#include <sstream>
#include <string>
#include <chrono>
#include <random>
#include <memory>
#include <cstdint>
#include <cstdlib>
#include <cstdio>
#include <stdexcept>
#include <cerrno>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#ifndef PSAPI_VERSION
#define PSAPI_VERSION 1
#endif
#include <windows.h>
#include <psapi.h>
#else
#include <sys/resource.h>
#include <sys/stat.h>
#endif

#include "../src/contact.h"
#include "../src/dataset_loader.h"
#include "../src/linked_list.h"
#include "../src/sorted_array.h"
#include "../src/interval_tree.h"

using namespace std;
using Clock = chrono::steady_clock;

const int SIZES[] = {10000, 25000, 50000, 100000};
const char* NAMES[] = {"LinkedList", "SortedArray", "IntervalTree"};
const int TRIALS = 3;
const int BLOCKS = 500;
const int TOTAL = 10000;
const int EXTRA = 2000;
const int HORIZON = 2628000;
const unsigned SEED = 20261219;

enum Kind { SEARCH, CONFLICT, INSERT, CANCEL };
struct Operation
{
    Kind kind;
    Contact contact;
    bool expected;
};

double milliseconds(Clock::time_point a, Clock::time_point b)
{
    return chrono::duration<double, milli>(b - a).count();
}

// Peak resident process memory through the time this function is called.
// Windows returns bytes. Linux getrusage returns KiB.
double peakRamMB()
{
#ifdef _WIN32
    PROCESS_MEMORY_COUNTERS info{};
    info.cb = sizeof(info);
    if (!GetProcessMemoryInfo(GetCurrentProcess(), &info, sizeof(info)))
        throw runtime_error("GetProcessMemoryInfo failed");
    return static_cast<double>(info.PeakWorkingSetSize) / 1000000.0;
#else
    struct rusage info{};
    if (getrusage(RUSAGE_SELF, &info) != 0)
        throw runtime_error("getrusage failed");
#ifdef __APPLE__
    return static_cast<double>(info.ru_maxrss) / 1000000.0;
#else
    return static_cast<double>(info.ru_maxrss) * 1024.0 / 1000000.0;
#endif
#endif
}

// Stream conversion also works with older MinGW C++14 installations.
template <typename Number>
string numberText(Number value)
{
    ostringstream out;
    out << value;
    return out.str();
}

void ensure(bool condition, const string& message)
{
    if (!condition)
        throw runtime_error(message);
}

// A deterministic fingerprint makes accidental input/workload changes visible.
void hashValue(uint64_t& h, uint32_t value)
{
    for (int i = 0; i < 4; i++)
    {
        h ^= static_cast<unsigned char>(value & 255u);
        h *= UINT64_C(1099511628211);
        value >>= 8;
    }
}

void hashContact(uint64_t& h, const Contact& c)
{
    hashValue(h, c.id);
    hashValue(h, c.satelliteId);
    hashValue(h, c.start);
    hashValue(h, c.end);
}

uint64_t datasetHash(const Contact* records, int n)
{
    uint64_t h = UINT64_C(14695981039346656037);
    for (int i = 0; i < n; i++)
        hashContact(h, records[i]);
    return h;
}

uint64_t workloadHash(const Operation* ops)
{
    uint64_t h = UINT64_C(14695981039346656037);
    for (int i = 0; i < TOTAL; i++)
    {
        hashValue(h, ops[i].kind);
        hashContact(h, ops[i].contact);
        hashValue(h, ops[i].expected ? 1 : 0);
    }
    return h;
}

// Reference model used BEFORE timing. Its plain scan provides independent
// expected answers and its active flags track records after each update.
class WorkloadBuilder
{
    const Contact* original;
    int n;
    unique_ptr<bool[]> active;
    Contact added[EXTRA];
    bool addedActive[EXTRA] = {};
    int used = 0;
    Operation* ops;
    int position = 0;
    mt19937 rng{SEED};

    int randomBelow(int limit)
    {
        return static_cast<int>(rng() % static_cast<unsigned>(limit));
    }

    Contact pickOriginal() // Choose a currently active original record.
    {
        int i;
        do { i = randomBelow(n); } while (!active[i]);
        return original[i];
    }

    void append(Kind k, const Contact& c, bool expected)
    {
        ensure(position < TOTAL, "Too many operations");
        ops[position++] = Operation{k, c, expected};
    }

    Contact insertNew()
    {
        ensure(used < EXTRA, "Too many inserted records");
        int start = randomBelow(HORIZON);
        Contact c{100001 + used, 1 + randomBelow(500),
                  start, start + 5 + randomBelow(56)};
        added[used] = c;
        addedActive[used] = true;
        used++;
        append(INSERT, c, true);
        return c;
    }

    void cancelExisting(const Contact& c)
    {
        if (c.id <= n)
        {
            ensure(active[c.id - 1], "Reference double cancellation");
            active[c.id - 1] = false;
        }
        else
        {
            int i = c.id - 100001;
            ensure(i >= 0 && i < used && addedActive[i],
                   "Reference extra cancellation failed");
            addedActive[i] = false;
        }
        append(CANCEL, c, true);
    }

    bool scanConflict(const Contact& q) const
    {
        for (int i = 0; i < n; i++)
            if (active[i] && overlaps(original[i], q))
                return true;
        for (int i = 0; i < used; i++)
            if (addedActive[i] && overlaps(added[i], q))
                return true;
        return false;
    }

    void query(const Contact& q)
    {
        append(CONFLICT, q, scanConflict(q));
    }

    void randomQuery()
    {
        int start = randomBelow(HORIZON);
        query(Contact{0, 0, start, start + 5 + randomBelow(56)});
    }

public:
    WorkloadBuilder(const Contact* input, int count, Operation* output)
        : original(input), n(count), active(new bool[count]), ops(output)
    {
        for (int i = 0; i < n; i++)
            active[i] = true;
    }

    void build()
    {
        // In every block the original population is replaced gradually.
        // Two new records are temporary and two replace original records.
        for (int b = 0; b < BLOCKS; b++)
        {
            Contact hit = pickOriginal();
            append(SEARCH, hit, true);                  // 1
            query(hit);                                 // 2, guaranteed hit
            Contact temp1 = insertNew();                // 3
            query(temp1);                               // 4, guaranteed hit
            Contact old1 = pickOriginal();
            cancelExisting(old1);                       // 5
            append(SEARCH, old1, false);                // 6
            randomQuery();                              // 7
            Contact replacement1 = insertNew();          // 8
            append(SEARCH, replacement1, true);         // 9
            randomQuery();                              // 10
            cancelExisting(temp1);                      // 11
            query(Contact{0, 0, 3000000, 3000030});      // 12, guaranteed miss
            Contact temp2 = insertNew();                // 13
            append(SEARCH, temp1, false);               // 14
            Contact old2 = pickOriginal();
            cancelExisting(old2);                       // 15
            insertNew();                                // 16
            randomQuery();                              // 17
            cancelExisting(temp2);                      // 18
            append(SEARCH, pickOriginal(), true);      // 19
            randomQuery();                              // 20
        }
        ensure(position == TOTAL && used == EXTRA, "Incorrect workload length");
    }
};

struct Result
{
    int structure = 0, n = 0, trial = 0;
    uint64_t dataHash = 0, traceHash = 0;
    int matched = 0, finalSize = 0, searchHits = 0, conflictHits = 0;
    double buildMs = 0, mixedMs = 0;
    double searchMs = 0, conflictMs = 0, insertMs = 0, cancelMs = 0;
    double peakMB = 0;
};

template <typename Structure>
Result measure(const Contact* records, const Operation* ops, Result r)
{
    Structure store;
    auto begin = Clock::now();
    bool loaded = store.bulkLoad(records, r.n);
    auto end = Clock::now();
    r.buildMs = milliseconds(begin, end);
    ensure(loaded && store.size() == r.n, "Initial bulk load failed");

    double elapsed[4] = {};
    int counts[4] = {};
    auto mixedBegin = Clock::now();

    for (int i = 0; i < TOTAL; i++)
    {
        const Operation& op = ops[i];
        bool ok = false;
        auto start = Clock::now();
        switch (op.kind)
        {
        case SEARCH:   ok = store.search(op.contact);   break;
        case CONFLICT: ok = store.conflict(op.contact); break;
        case INSERT:   ok = store.insert(op.contact);   break;
        case CANCEL:   ok = store.cancel(op.contact);   break;
        }
        auto stop = Clock::now();

        elapsed[op.kind] += milliseconds(start, stop);
        counts[op.kind]++;
        // Verify after the individual stopwatch has stopped.
        if (ok != op.expected)
            throw runtime_error("Incorrect result at operation " + numberText(i + 1));
        r.matched++;
        if (op.kind == SEARCH && ok) r.searchHits++;
        if (op.kind == CONFLICT && ok) r.conflictHits++;
    }

    r.mixedMs = milliseconds(mixedBegin, Clock::now());
    r.searchMs = elapsed[SEARCH];
    r.conflictMs = elapsed[CONFLICT];
    r.insertMs = elapsed[INSERT];
    r.cancelMs = elapsed[CANCEL];

    // Take the peak reading while the tested data structure is still alive.
    r.peakMB = peakRamMB();
    r.finalSize = store.size();
    ensure(r.finalSize == r.n && r.matched == TOTAL
        && counts[SEARCH] == 2500 && counts[CONFLICT] == 3500
        && counts[INSERT] == 2000 && counts[CANCEL] == 2000,
        "Workload counts or final size incorrect");

    // Check the final presence/absence of every changed key outside timing.
    // In this trace each key is inserted at most once and cancelled at most once.
    for (int i = 0; i < TOTAL; i++)
        if (ops[i].kind == CANCEL)
            ensure(!store.search(ops[i].contact), "Cancelled key still present");
    for (int b = 0; b < BLOCKS; b++)
    {
        const int base = b * 20;
        ensure(store.search(ops[base + 7].contact)
               && store.search(ops[base + 15].contact),
               "Replacement key missing");
    }
    return r;
}

const char* RAW_HEADER =
    "structure,n,trial,operations,matched,final_size,search_hits,conflict_hits,"
    "build_ms,mixed_wall_ms,search_ms,conflict_ms,insert_ms,cancel_ms,peak_ram_mb,"
    "ops_per_second,dataset_hash,workload_hash";

void writeRaw(ostream& out, const Result& r)
{
    out << NAMES[r.structure - 1] << ',' << r.n << ',' << r.trial
        << ',' << TOTAL << ',' << r.matched << ',' << r.finalSize
        << ',' << r.searchHits << ',' << r.conflictHits
        << fixed << setprecision(6)
        << ',' << r.buildMs << ',' << r.mixedMs << ',' << r.searchMs
        << ',' << r.conflictMs << ',' << r.insertMs << ',' << r.cancelMs
        << ',' << r.peakMB << ',' << TOTAL * 1000.0 / r.mixedMs
        << ',' << r.dataHash << ',' << r.traceHash << '\n';
}

string prefix(long long stamp)
{
    return "benchmarks/results_" + numberText(stamp);
}

int sizeIndex(int n)
{
    for (int i = 0; i < 4; i++)
        if (SIZES[i] == n) return i;
    return -1;
}

void worker(int structure, int n, int trial, long long stamp)
{
    ensure(structure >= 1 && structure <= 3
           && sizeIndex(n) >= 0 && trial >= 1 && trial <= TRIALS
           && stamp > 0, "Invalid worker arguments");

    unique_ptr<Contact[]> records(new Contact[n]);
    ensure(loadDataset("data/contact_windows.csv", records.get(), n),
           "Cannot load generated dataset. Run generator from repository root.");
    for (int i = 0; i < n; i++)
        ensure(records[i].id == i + 1 && valid(records[i])
               && records[i].start < HORIZON && records[i].end <= HORIZON + 60,
               "Dataset does not match the original generator format");

    unique_ptr<Operation[]> ops(new Operation[TOTAL]);
    {
        WorkloadBuilder builder(records.get(), n, ops.get());
        builder.build();
    } // Reference model released before building the tested structure.

    Result r;
    r.structure = structure;
    r.n = n;
    r.trial = trial;
    r.dataHash = datasetHash(records.get(), n);
    r.traceHash = workloadHash(ops.get());

    if (structure == 1) r = measure<LinkedList>(records.get(), ops.get(), r);
    else if (structure == 2) r = measure<SortedArray>(records.get(), ops.get(), r);
    else r = measure<IntervalTree>(records.get(), ops.get(), r);

    ofstream out(prefix(stamp) + ".tmp", ios::app);
    ensure(static_cast<bool>(out), "Cannot append trial result");
    writeRaw(out, r);
    out.close();
    ensure(static_cast<bool>(out), "Cannot save trial result");
    cout << "PASS " << NAMES[structure - 1] << " N=" << n
         << " trial=" << trial << " | " << r.matched << "/" << TOTAL
         << " correct | mixed " << fixed << setprecision(3) << r.mixedMs
         << " ms | peak RAM " << r.peakMB << " MB" << endl;
}

int structureIndex(const string& name)
{
    for (int i = 0; i < 3; i++)
        if (name == NAMES[i]) return i;
    return -1;
}

Result readRawRow(string line)
{
    for (char& ch : line)
        if (ch == ',') ch = ' ';
    istringstream in(line);
    string name;
    int operations;
    double throughput;
    Result r;
    ensure(static_cast<bool>(
        in >> name >> r.n >> r.trial >> operations >> r.matched
        >> r.finalSize >> r.searchHits >> r.conflictHits
        >> r.buildMs >> r.mixedMs >> r.searchMs >> r.conflictMs
        >> r.insertMs >> r.cancelMs >> r.peakMB >> throughput
        >> r.dataHash >> r.traceHash), "Invalid trial CSV row");
    string extra;
    ensure(!(in >> extra), "Unexpected fields in trial CSV");
    r.structure = structureIndex(name) + 1;
    ensure(r.structure > 0 && sizeIndex(r.n) >= 0
           && r.trial >= 1 && r.trial <= TRIALS
           && operations == TOTAL && r.matched == TOTAL
           && r.finalSize == r.n && r.mixedMs > 0 && r.peakMB > 0,
           "Trial row failed validation");
    return r;
}

double median(double a, double b, double c)
{
    if (a > b) { double t = a; a = b; b = t; }
    if (b > c) { double t = b; b = c; c = t; }
    if (a > b) { double t = a; a = b; b = t; }
    return b;
}

double medianField(const Result* rows, double Result::*field)
{
    return median(rows[0].*field, rows[1].*field, rows[2].*field);
}

void makeSummary(const string& raw, const string& summary)
{
    Result rows[4][3][TRIALS];
    bool seen[4][3][TRIALS] = {};
    ifstream in(raw);
    string line;
    ensure(static_cast<bool>(getline(in, line)) && line == RAW_HEADER,
           "Missing raw benchmark header");
    int count = 0;
    while (getline(in, line))
    {
        Result r = readRawRow(line);
        int i = sizeIndex(r.n), j = r.structure - 1, k = r.trial - 1;
        ensure(!seen[i][j][k], "Duplicate benchmark trial");
        seen[i][j][k] = true;
        rows[i][j][k] = r;
        count++;
    }
    ensure(count == 4 * 3 * TRIALS, "Not all 36 trials completed");

    // Verify that all repetitions and structures used identical input and trace.
    for (int i = 0; i < 4; i++)
        for (int j = 0; j < 3; j++)
            for (int k = 0; k < TRIALS; k++)
            {
                const Result& r = rows[i][j][k];
                const Result& ref = rows[i][0][0];
                ensure(seen[i][j][k] && r.dataHash == ref.dataHash
                    && r.traceHash == ref.traceHash
                    && r.searchHits == ref.searchHits
                    && r.conflictHits == ref.conflictHits,
                    "Input or workload differs between structures or trials");
            }

    ofstream out(summary);
    ensure(static_cast<bool>(out), "Cannot create summary CSV");
    out << "structure,n,trials,operations,matched_per_trial,search_hits,conflict_hits,"
        << "build_ms_median,mixed_wall_ms_median,search_ms_median,conflict_ms_median,"
        << "insert_ms_median,cancel_ms_median,peak_ram_mb_median,ops_per_second_median,"
        << "mixed_wall_ms_min,mixed_wall_ms_max\n";
    out << fixed << setprecision(6);
    for (int i = 0; i < 4; i++)
    {
        cout << "\nN=" << SIZES[i] << " | median of three trials\n";
        for (int j = 0; j < 3; j++)
        {
            const Result* p = rows[i][j];
            double mixed = medianField(p, &Result::mixedMs);
            double ram = medianField(p, &Result::peakMB);
            double lo = p[0].mixedMs, hi = lo;
            for (int k = 1; k < TRIALS; k++)
            {
                if (p[k].mixedMs < lo) lo = p[k].mixedMs;
                if (p[k].mixedMs > hi) hi = p[k].mixedMs;
            }

            out << NAMES[j] << ',' << SIZES[i] << ',' << TRIALS << ',' << TOTAL
                << ',' << p[0].matched << ',' << p[0].searchHits << ',' << p[0].conflictHits
                << ',' << medianField(p, &Result::buildMs) << ',' << mixed
                << ',' << medianField(p, &Result::searchMs)
                << ',' << medianField(p, &Result::conflictMs)
                << ',' << medianField(p, &Result::insertMs)
                << ',' << medianField(p, &Result::cancelMs)
                << ',' << ram << ',' << TOTAL * 1000.0 / mixed
                << ',' << lo << ',' << hi << '\n';

            cout << "  " << left << setw(15) << NAMES[j] << right
                 << fixed << setprecision(3) << setw(12) << mixed << " ms"
                 << setw(10) << ram << " MB\n";
        }
    }
    out.close();
    ensure(static_cast<bool>(out), "Cannot save summary CSV");
}

void runSuite()
{
#ifdef _WIN32
    CreateDirectoryA("benchmarks", nullptr);
    const string executable = ".\\orbit_benchmark.exe";
#else
    mkdir("benchmarks", 0777);
    const string executable = "./orbit_benchmark.exe";
#endif
    long long stamp = chrono::duration_cast<chrono::milliseconds>(
        chrono::system_clock::now().time_since_epoch()).count();
    string base = prefix(stamp);
    string temp = base + ".tmp";
    string raw = base + ".csv";
    string summaryTemp = base + "_summary.tmp";
    string summary = base + "_summary.csv";

    ensure(!ifstream(temp) && !ifstream(raw) && !ifstream(summary)
           && !ifstream(summaryTemp), "Output name already exists. Run again.");
    {
        ofstream out(temp);
        ensure(static_cast<bool>(out), "Cannot create benchmark output");
        out << RAW_HEADER << '\n';
        out.close();
        ensure(static_cast<bool>(out), "Cannot write benchmark header");
    }
    cout << "OrbitSlot comparative benchmark\n"
         << "4 dataset sizes x 3 structures x 3 trials = 36 fresh processes\n"
         << "Each trial runs 10,000 mixed operations. Please wait.\n"
         << "Partial results (until complete): " << temp << endl;

    for (int n : SIZES)
        for (int t = 1; t <= TRIALS; t++)
            for (int offset = 0; offset < 3; offset++)
            {
                // Rotate the order in each trial to reduce order-related bias.
                int s = (t - 1 + offset) % 3 + 1;
                // Fixed executable and numeric arguments only.
                string command = executable + " --worker " + numberText(s)
                    + " " + numberText(n) + " " + numberText(t)
                    + " " + numberText(stamp);
                if (system(command.c_str()) != 0)
                    throw runtime_error("A worker failed. Partial output remains .tmp.");
            }

    makeSummary(temp, summaryTemp);
    ensure(rename(temp.c_str(), raw.c_str()) == 0, "Cannot publish raw CSV");
    ensure(rename(summaryTemp.c_str(), summary.c_str()) == 0,
           "Cannot publish summary CSV");
    cout << "\nAll 36 trials passed. All dataset and workload fingerprints match.\n"
         << "Raw results: " << raw << '\n'
         << "Median summary: " << summary << endl;
}

long long parseNumber(const char* value)
{
    istringstream in(value);
    long long number;
    char extra;
    ensure(static_cast<bool>(in >> number) && !(in >> extra), "Bad numeric argument");
    return number;
}

int main(int argc, char* argv[])
{
    try
    {
        if (argc == 1)
            runSuite();
        else if (argc == 6 && string(argv[1]) == "--worker")
        {
            long long s = parseNumber(argv[2]), n = parseNumber(argv[3]);
            long long trial = parseNumber(argv[4]), stamp = parseNumber(argv[5]);
            ensure(s >= 1 && s <= 3 && n >= 10000 && n <= 100000
                   && trial >= 1 && trial <= TRIALS, "Invalid worker argument");
            worker(static_cast<int>(s), static_cast<int>(n),
                   static_cast<int>(trial), stamp);
        }
        else
            throw runtime_error("Run orbit_benchmark.exe without arguments");
    }
    catch (const exception& e)
    {
        cerr << "BENCHMARK FAILED: " << e.what() << endl;
        return 1;
    }
    return 0;
}
