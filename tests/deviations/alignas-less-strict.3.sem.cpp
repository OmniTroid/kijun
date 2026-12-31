// expect: ill-formed
// [dcl.align]/5: for a class, its example
struct alignas(8) S {};
struct alignas(1) U { S s; };
int main() { return 0; }
