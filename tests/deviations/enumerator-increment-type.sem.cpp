// expect: exit 4
// [dcl.enum]/5: the type of an enumerator whose incremented value does not fit the previous type
enum E { c = 2147483647, d, e = sizeof(d) };
int main() { return e; }
