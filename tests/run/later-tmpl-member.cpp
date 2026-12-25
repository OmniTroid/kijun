// expect: not in the reference yet
// [temp.mem]: a member function template
struct S { template <class T> T get(T x) { return x; } };
int main() { S s; return s.get(5); }
