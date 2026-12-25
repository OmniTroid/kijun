// expect: exit 4
// [dcl.enum]/5: after an enumerator of type char
enum E { c = (char)127, d, e = sizeof(d) };
int main() { return e; }
