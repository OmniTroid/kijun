// expect: ill-formed
// [class.member.lookup]/3: a member declaration of a nested class is not a complete-class context,
// so a member type of the enclosing class declared later is not found
struct O { struct I { T x; }; typedef int T; };
int main() { return 0; }
