// expect: not in the reference yet
// [temp.arg.explicit]: a function template with an explicit template argument
template <class T> T sq(T x) { return x * x; }
int main() { return sq<int>(2); }
