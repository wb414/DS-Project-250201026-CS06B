#pragma once
#include <fstream>
#include <sstream>
#include <string>
#include "contact.h"

inline bool loadDataset(const std::string& path,
                        Contact* records, int n)
{
    if (records == nullptr || n <= 0)
        return false;

    std::ifstream file(path);
    std::string line;

    if (!std::getline(file, line))
        return false;

    if (!line.empty() && line.back() == '\r')
        line.pop_back();

    if (line != "id,satelliteId,start,end")
        return false;

    for (int i = 0; i < n; i++)
    {
        if (!std::getline(file, line))
            return false;

        std::stringstream row(line);

        Contact c{};
        char comma1, comma2, comma3;

        if (!(row >> c.id >> comma1
                  >> c.satelliteId >> comma2
                  >> c.start >> comma3 >> c.end))
            return false;

        if (comma1 != ',' || comma2 != ',' ||
            comma3 != ',' || !valid(c))
            return false;

        row >> std::ws;

        if (!row.eof())
            return false;

        records[i] = c;
    }

    return true;
}
