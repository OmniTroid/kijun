// expect: not in the reference yet
// [class.friend]: a friend function
class S { int v = 3; friend int get(const S&); };
int get(const S& s) { return s.v; }
int main() { S s; return get(s); }
