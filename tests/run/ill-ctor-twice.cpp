// expect: ill-formed
// [class.mem.general]/8: a constructor declared twice
struct S { S(int); S(int); }; int main() { return 0; }
