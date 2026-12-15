#include <iostream>
#include <cassert>
#include "contact.h"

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

    return 0;
}