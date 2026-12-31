// expect: ill-formed
// [dcl.align]/6 (S79): a member class declared alignas(8) and defined in its class with another alignment
struct T { struct alignas(8) S; struct alignas(16) S { char c; }; };
int main() { return 0; }
