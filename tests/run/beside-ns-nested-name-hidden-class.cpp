// expect: exit 7
// [basic.lookup.qual.general]/1: a name before `::` considers only namespaces and types, so `x::v` and
// `x::e` find the class that the variable declared after it hides
struct x { static int v; enum { e = 4 }; };
int x::v = 3;
int x = 0;
int main() { return x::v + x::e + x; }
