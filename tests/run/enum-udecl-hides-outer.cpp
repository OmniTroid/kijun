// expect: exit 0
// [basic.lookup.unqual]/2: the block's using-declarators hide the global variable of the name
int a = 5;
enum class E { a = 2 };
int main() { using enum E; return (int)a == 2 ? 0 : 1; }
