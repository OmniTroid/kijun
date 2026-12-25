// expect: exit 1
// [dcl.enum]/2 and /5: unsigned long can hold the incremented value
enum E { c = 9223372036854775807, d, up = (d > c) };
int main() { return up; }
