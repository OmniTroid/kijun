// expect: ill-formed
// [class.mem.general]/8: a member shall not be declared twice in the member-specification, except that a nested class can be
// declared and then later defined: a declaration after its definition (S79)
struct T { struct U { char c; }; struct U; };
int main() { return 0; }
