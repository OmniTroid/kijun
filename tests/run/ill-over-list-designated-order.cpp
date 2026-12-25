// expect: ill-formed
// [over.ics.list]/2 (note and example): the order of the designators does not matter to the
// sequence, so {.x = 1, .y = 2} converts to both A and B and the call is ambiguous
struct A { int x, y; };
struct B { int y, x; };
int g(A) { return 1; }
int g(B) { return 2; }
int main() { return g({.x = 1, .y = 2}); }
