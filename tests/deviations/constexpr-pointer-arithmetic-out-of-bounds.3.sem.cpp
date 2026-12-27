// expect: ill-formed
// [expr.add]/4 and its footnote: an object that is not an array element is the element of a single-element array,
// so `&g + 2` is out of it
int g;
constexpr int* p = &g + 2;
int main() { return 0; }
