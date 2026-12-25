// expect: ill-formed
// [class.mem.general]/7, [class.member.lookup]/3: the initializer of a static data member in its
// class is not a complete-class context, so a member declared later is not found
struct C { static const int a = b; static const int b = 1; };
int main() { return 0; }
