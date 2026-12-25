// expect: exit 5
// [basic.scope.hiding]/1, [class.nest]/1: a member type of a nested class hides one of the
// enclosing class of the same name
struct O { typedef int T; struct I { typedef char T; T c; }; };
int main() { return sizeof(O::I) + sizeof(O::T); }
