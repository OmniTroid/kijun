// expect: exit 0
// [basic.scope.scope]/6, [basic.link]/3, /8: no header is included, so nothing in the unit declares the
// namespace std, and a const variable of namespace scope has internal linkage, so it is not the same entity
// as the library's namespace std of another translation unit
const int std = 1;
int main() { return std - 1; }
