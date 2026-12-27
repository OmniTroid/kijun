// expect: not in the reference yet
// [class.temporary]/6: a reference member of an aggregate bound to a static_cast's temporary; reference members bound
// to temporaries in aggregate initialization stop
struct T { const int& r; };
int main() { T t{static_cast<const int&>(1)}; return t.r - 1; }
