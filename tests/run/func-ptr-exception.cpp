// expect: exit 0
// [except.throw]/3, [except.handle]/3 (S92): a thrown function is converted to a pointer to function ([expr.throw]/2), which a
// handler of that pointer type matches, and no handler of type void* does ([conv.ptr]/2: object pointers only)
int g(int x) { return x + 1; }
int main() {
  try {
    throw g;
  } catch (void*) {
    return 1;
  } catch (int (*f)(int)) {
    return f(1) - 2;
  }
  return 3;
}
