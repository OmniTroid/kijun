// expect: ill-formed
// [basic.link]/8, /11: in a class, a member class hidden by a data member, then a member enumeration of
// its name
struct S { struct x; int x; enum x { a }; };
int main() { return 0; }
