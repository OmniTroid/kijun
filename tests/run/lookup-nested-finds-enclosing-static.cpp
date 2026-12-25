// expect: exit 2
// [class.nest]/1, [basic.lookup.unqual]: a member function of a nested class finds a static
// member of the enclosing class unqualified
struct O { static const int k = 2; struct I { int f() { return k; } }; };
int main() { O::I i; return i.f(); }
