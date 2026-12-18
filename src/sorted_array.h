#pragma once
#include "contact.h"

class SortedArray
{
private:

    struct Entry
    {
        Contact data;
        int maxEnd;
    };

    int capacity = 4;
    int count = 0;

    Entry* entries = new Entry[capacity];

    // Compare two composite keys
    static bool lessKey(const Contact& a, const Contact& b)
    {
        if (a.start != b.start)
            return a.start < b.start;

        return a.id < b.id;
    }

    // Find the correct position using binary search
    int lowerBound(const Contact& key) const
    {
        int low = 0;
        int high = count;

        while (low < high)
        {
            int mid = low + (high - low) / 2;

            if (lessKey(entries[mid].data, key))
                low = mid + 1;
            else
                high = mid;
        }

        return low;
    }

    // Increase array capacity
    void expand()
    {
        int newCapacity = capacity * 2;

        Entry* temp = new Entry[newCapacity];

        for (int i = 0; i < count; i++)
        {
            temp[i] = entries[i];
        }

        delete[] entries;

        entries = temp;
        capacity = newCapacity;
    }

    // Recalculate prefix maximum values
    void updatePrefix(int from)
    {
        for (int i = from; i < count; i++)
        {
            entries[i].maxEnd = entries[i].data.end;

            if (i > 0 &&
                entries[i - 1].maxEnd > entries[i].maxEnd)
            {
                entries[i].maxEnd = entries[i - 1].maxEnd;
            }
        }
    }

public:

    SortedArray() = default;

    SortedArray(const SortedArray&) = delete;
    SortedArray& operator=(const SortedArray&) = delete;

    // Search for an existing record
    bool search(const Contact& key) const
    {
        int pos = lowerBound(key);

        return pos < count &&
               sameKey(entries[pos].data, key);
    }

    // Insert a new contact record
    bool insert(const Contact& c)
    {
        if (!valid(c))
            return false;

        int pos = lowerBound(c);

        if (pos < count &&
            sameKey(entries[pos].data, c))
        {
            return false;
        }

        if (count == capacity)
            expand();

        for (int i = count; i > pos; i--)
        {
            entries[i] = entries[i - 1];
        }

        entries[pos] = Entry{c, c.end};

        count++;

        updatePrefix(pos);

        return true;
    }

    // Detect overlapping communication windows
    bool conflict(const Contact& q) const
    {
        if (q.start < 0 || q.start >= q.end)
            return false;

        int low = 0;
        int high = count;

        while (low < high)
        {
            int mid = low + (high - low) / 2;

            if (entries[mid].data.start < q.end)
                low = mid + 1;
            else
                high = mid;
        }

        return low > 0 &&
               entries[low - 1].maxEnd > q.start;
    }

    // Cancel an existing contact request
    bool cancel(const Contact& key)
    {
        int pos = lowerBound(key);

        if (pos == count ||
            !sameKey(entries[pos].data, key))
        {
            return false;
        }

        for (int i = pos; i < count - 1; i++)
        {
            entries[i] = entries[i + 1];
        }

        count--;

        updatePrefix(pos);

        return true;
    }

    // Return the number of stored records
    int size() const
    {
        return count;
    }

    private:
    // Sort entries[first ... last-1]. The index 'last' is excluded.
    void mergeSort(Entry* temp, int first, int last)
    {
        if (last - first <= 1)
            return;

        int mid = first + (last - first) / 2;
        mergeSort(temp, first, mid);
        mergeSort(temp, mid, last);

        // Both halves are sorted. Compare their next unused entries.
        int left = first;
        int right = mid;
        int out = first;

        while (left < mid && right < last)
        {
            if (lessKey(entries[right].data, entries[left].data))
                temp[out++] = entries[right++];
            else
                temp[out++] = entries[left++];
        }

        // One half may still have entries left.
        while (left < mid)
            temp[out++] = entries[left++];
        while (right < last)
            temp[out++] = entries[right++];

        for (int i = first; i < last; i++)
            entries[i] = temp[i];
    }

public:
    // Load an empty array. The caller's original records stay in CSV order.
    bool bulkLoad(const Contact* records, int n)
    {
        if (count != 0 || records == nullptr || n <= 0)
            return false;

        for (int i = 0; i < n; i++)
            if (!valid(records[i]))
                return false;

        // The full batch size is known, so allocate enough space in one go.
        if (n > capacity)
        {
            Entry* larger = new Entry[n];
            delete[] entries;
            entries = larger;
            capacity = n;
        }

        for (int i = 0; i < n; i++)
            entries[i] = Entry{records[i], records[i].end};

        // Reuse one temporary array for every recursive call.
        Entry* temp = new Entry[n];
        mergeSort(temp, 0, n);
        delete[] temp;

        // Equal (start, id) keys are now neighbours.
        // count stays zero if the batch is rejected.
        for (int i = 1; i < n; i++)
            if (sameKey(entries[i - 1].data, entries[i].data))
                return false;

        count = n;
        updatePrefix(0);
        return true;
    }

    ~SortedArray()
    {
        delete[] entries;
    }
};