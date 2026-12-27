// expect: ill-formed
// [basic.scope.scope]/6: `const int` is not `int` ([basic.type.qualifier]/1)
using CI = int;
using CI = const int;
int main() { return 0; }
