// expect: exit 4
// [basic.lookup.qual.general]/1, [class.mfct]/2: the nested-name-specifier of a member function's
// definition may be a typedef-name for the class.
struct D { int f(); int v; };
typedef D DD;
int DD::f() { return v; }
int main() { D d{4}; return d.f(); }
