// expect: ill-formed
// [class.mem.general]/4: a member-declaration declares at least one member name; an unnamed
// class without declarators is no member
struct S { struct { int x; }; int y; }; int main() { S s{}; return s.y; }
