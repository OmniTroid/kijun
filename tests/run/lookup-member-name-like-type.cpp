// expect: exit 7
// [expr.ref]/1, [basic.lookup.qual.general]: the member named after `.` is looked up in the class, so a
// data member named like a typedef-name of namespace scope is found
typedef int T;
struct S { int T; };
int main() { S s{3}; T t = 4; return s.T + t; }
