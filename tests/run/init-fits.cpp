// expect: exit 5
// narrowing does not apply where the constant fits ([dcl.init.list]/7)
int main() { const int k = 5; char c{k}; unsigned char u = {255}; signed char s[2] = {-128, 127}; bool b{1}; return c + (u == 255 && s[0] == -128 && b ? 0 : 1); }
