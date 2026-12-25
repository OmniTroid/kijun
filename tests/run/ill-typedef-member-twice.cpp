// expect: ill-formed
// [class.mem.general]/8: a member typedef declared twice
struct A { typedef int T; typedef int T; }; int main() { return 0; }
