// expect: ill-formed
// [over.match.list]/1: copy-list-initialization that selects an explicit constructor
struct S { explicit S(int, int) {} }; int main() { S s = {1, 2}; return 0; }
