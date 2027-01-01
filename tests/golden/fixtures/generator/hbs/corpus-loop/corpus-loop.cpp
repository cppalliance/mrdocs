// The template loops over the symbols of the corpus with `#each`. The order of
// the corpus is not fixed, so it sorts them by name.
namespace shapes {
struct circle {};
struct square {};
void draw(circle const&);
}
