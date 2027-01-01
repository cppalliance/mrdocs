// Drive the symbols of the corpus through Array.prototype. The corpus is a
// set, and `[...ctx.corpus]` is an array of its symbols, so `filter`,
// `forEach`, `map` and `for...of` must all see every symbol and the
// `set` trap must still reach the live Symbol when called on an element
// produced by them.

mrdocs.register_transform("array-methods", function(ctx)
{
    var symbols = [...ctx.corpus];
    if (!Array.isArray(symbols))
        throw new Error("[...ctx.corpus] is not an array");

    var functions = symbols.filter(function(sym) {
        return sym.kind === "function";
    });

    // The order of the corpus is not stable across platforms, so
    // nothing here may depend on an element's position: the new name is
    // built from the function's own name and the count of functions.
    var names = functions.map(function(sym) { return sym.name; });
    var total = 0;
    for (var sym of symbols)
        ++total;
    if (total < functions.length || names.length !== functions.length)
        throw new Error("iteration and map disagree on the symbol count");

    functions.forEach(function(sym) {
        sym.name = "renamed_" + sym.name + "_of_" + functions.length + "_functions";
    });
});
