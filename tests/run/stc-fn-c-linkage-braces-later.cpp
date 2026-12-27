// expect: exit 4
// [dcl.link]/5, its example: f4 declared static in a linkage-specification has no language linkage, and a
// later declaration of it in a linkage-specification has none either
extern "C" { static int f4(); }
extern "C" int f4() { return 4; }
int main() { return f4(); }
