// expect: exit 2
// [over.match.copy]/1.1: an explicit constructor is not a converting constructor, so it gives no
// implicit conversion sequence ([over.ics.user]) and only f(Y) is viable
struct X { explicit X(int) {} };
struct Y { Y(int) {} };
int f(X) { return 1; }
int f(Y) { return 2; }
int main() { return f(1); }
