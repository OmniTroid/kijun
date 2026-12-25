// expect: not in the reference yet
// [class.conv.fct]/2: an explicit conversion function
struct S { explicit operator bool() const { return true; } };
int main() { S s; return s ? 1 : 0; }
