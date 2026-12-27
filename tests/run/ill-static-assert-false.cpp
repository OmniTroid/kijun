// expect: ill-formed
// [dcl.pre]/13: a condition that converts to false fails the declaration: the program is ill-formed, the
// diagnostic with the text of the static_assert-message (/14)
static_assert(1 == 2, "one is not two");
int main() { return 0; }
