// expect: exit 21
// [over.ics.list]/10: a list of one element that is not a list converts as the element; the
// standard sequence of {1} to int beats the user-defined one to the aggregate A (/8,
// [over.ics.rank]/2.1); with two elements only the aggregate is viable
struct A { int x, y; };
int f(int) { return 1; }
int f(A a) { return a.x + a.y; }
int main() { return f({1}) + f({7, 13}); }
