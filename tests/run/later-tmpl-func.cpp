// expect: not in the reference yet
// [temp.pre]: a function template
template <class T> T id(T x) { return x; }
int main() { return id(3); }
