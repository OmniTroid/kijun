// expect: ill-formed
// [class.mem.general]/8 (S79): two declarations of a nested class before its definition
struct T { struct U; struct U; struct U { char c; }; };
int main() { return 0; }
