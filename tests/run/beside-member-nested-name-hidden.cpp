// expect: exit 7
// [basic.lookup.qual.general]/1: `S::x::v` and `S::x::e`: the name before `::` finds the member class the
// data member hides
struct S { struct x { static int v; enum { e = 4 }; }; int x; };
int S::x::v = 3;
int main() { return S::x::v + S::x::e; }
