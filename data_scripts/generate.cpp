#include <iostream>
#include <fstream>
#include <random>

using namespace std;

int main()
{
    ofstream file("data/contact_windows.csv");

    if (!file)
    {
        cerr << "Cannot open output file.\n";
        return 1;
    }

    mt19937 rng(42);

    uniform_int_distribution<int> satellite(1, 500);
    uniform_int_distribution<int> startTime(0, 2627999);
    uniform_int_distribution<int> duration(5, 60);

    file << "id,satelliteId,start,end\n";

    for (int i = 1; i <= 100000; i++)
    {
        int sat = satellite(rng);
        int start = startTime(rng);
        int end = start + duration(rng);

        file << i << ','
             << sat << ','
             << start << ','
             << end << '\n';
    }

    file.close();

    if (!file)
    {
        cerr << "Write failed.\n";
        return 1;
    }

    cout << "100000 records generated.\n";

    return 0;
}