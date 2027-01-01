/** References into the tagfile MrDocs wrote for the constrained and dependent
    templates of output-tagfile-forms.cpp.

    The primary templates, @ref lib::constrained and @ref lib::dependent_value.
    A type-constraint may reject the arguments, so @ref lib::constrained<int*>
    names the primary template, and @ref lib::constrained<int*>::pointer, which
    only the partial specialization has, stays plain text. The partial
    specialization whose non-type parameter names a member of another,
    @ref lib::dependent_value<lib::member_type*, 1> and
    @ref lib::dependent_value<lib::member_type*, 1>::pointer. A member of the
    primary, @ref lib::dependent_value<int, 1>::primary.
*/
void
refs();
