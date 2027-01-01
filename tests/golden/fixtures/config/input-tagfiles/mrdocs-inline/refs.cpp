/** References into the tagfile MrDocs writes for a library with an inline
    namespace, read back from the file the output-tagfile fixture generates.

    The library is not in the corpus, so every name is answered by the
    tagfile alone. A tagfile does not record the setting of
    inline-namespace-members it was written with, so which names it answers
    depends on that setting.

    A namespace that is not inline, and its members, answer in every
    setting: @ref lib::v1, @ref lib::v1::widget, @ref lib::v2 and
    @ref lib::v2::widget.

    The names spelled with the inline namespace answer in @c keep and
    @c copy, which have a compound for it: @ref lib::v3,
    @ref lib::v3::widget, @ref lib::v3::nested and @ref lib::v3::nested::x.

    The hoisted names, without the inline namespace, answer in every
    setting: @ref lib::widget and @ref lib::x. Under @c move the tagfile
    lists them under the namespace around the inline namespace, and under
    @c keep and @c copy it lists them under both.

    The names of the nested inline namespace as the enclosing scopes see
    them answer in @c keep and @c copy: @ref lib::nested and
    @ref lib::v3::x.
*/
void
refs();
