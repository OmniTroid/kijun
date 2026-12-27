// expect: ill-formed
// [dcl.pre]/13, [conv.bool]: a null pointer constant contextually converted to bool is false
static_assert(nullptr);
int main() { return 0; }
