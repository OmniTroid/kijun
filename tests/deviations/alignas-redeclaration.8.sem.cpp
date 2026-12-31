// expect: ill-formed
// [dcl.align]/6 (S79): a member class declared alignas(16) in its class and defined outside it without an alignment-specifier
struct T { struct alignas(16) S; };
struct T::S { char c; };
int main() { return 0; }
