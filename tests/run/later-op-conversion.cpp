// expect: not in the reference yet
// [class.conv.fct]: a conversion function
struct S { operator int() const { return 7; } };
int main() { S s; return s; }
