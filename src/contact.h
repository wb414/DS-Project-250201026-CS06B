#pragma once

struct Contact
{
    int id;
    int satelliteId;
    int start;
    int end;
};

inline bool valid(const Contact& c)
{
    return c.id > 0 &&
           c.satelliteId > 0 &&
           c.start >= 0 &&
           c.start < c.end;
}

inline bool sameKey(const Contact& a, const Contact& b)
{
    return a.start == b.start && a.id == b.id;
}

inline bool overlaps(const Contact& a, const Contact& b)
{
    return a.start < b.end && b.start < a.end;
}