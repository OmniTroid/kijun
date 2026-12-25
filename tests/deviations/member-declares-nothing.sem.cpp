// expect: ill-formed
// [class.mem.general]/17: a member declaration without a member-declarator-list
struct S { int; int y; }; int main() { S s{1}; return s.y; }
