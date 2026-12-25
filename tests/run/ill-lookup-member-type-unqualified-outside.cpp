// expect: ill-formed
// [basic.lookup.unqual], [basic.scope.class]/1: a member type is not found unqualified outside its class
struct C { typedef int T; };
T x = 1;
int main() { return x; }
