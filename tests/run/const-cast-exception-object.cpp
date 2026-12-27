// expect: exit 7
// [except.throw]/3: the exception object's type has no top-level cv-qualifiers, so it is not a const object even when
// thrown from one and caught by a reference to const: modifying it is defined, and `throw;` rethrows it modified
const int c = 1;
int main() {
  try {
    try { throw c; }
    catch (const int& e) { const_cast<int&>(e) = 7; throw; }
  } catch (int x) { return x; }
  return 0;
}
