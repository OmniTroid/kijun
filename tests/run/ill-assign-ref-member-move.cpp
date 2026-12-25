// expect: ill-formed
// [class.copy.assign]/7: a reference member makes the implicit move assignment operator deleted, so it is ignored, and the copy assignment operator, deleted too, is selected
struct S { int& r; }; int main() { int i = 1, j = 2; S a{i}; a = S{j}; return i; }
