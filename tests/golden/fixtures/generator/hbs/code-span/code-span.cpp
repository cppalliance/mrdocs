/** Sets the value pointed to by `target`.

    The HTML form <code>*target</code> and the Doxygen @c new_value
    command render the same way as the Markdown backticks.

    Passing `*target ^ 1` as `new_value` flips the low bit.
 */
void set_value(int* target, int new_value);
