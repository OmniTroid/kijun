// expect: exit 7
// [dcl.link]/2: the declaration of a linkage-specification can be a function definition
extern "C" int h() { return 7; }
int main() { return h(); }
