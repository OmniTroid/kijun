// expect: ill-formed
// [dcl.pre]/1: a static_assert-declaration ends with `;`
static_assert(true)
int main() { return 0; }
