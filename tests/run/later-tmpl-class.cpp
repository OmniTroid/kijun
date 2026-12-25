// expect: not in the reference yet
// [temp.pre]: a class template
template <class T> struct B { T v; };
int main() { B<int> b{4}; return b.v; }
