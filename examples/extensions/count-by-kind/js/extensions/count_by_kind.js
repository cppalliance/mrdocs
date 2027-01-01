mrdocs.register_transform("count-by-kind", function(ctx) {
    var counts = {};
    for (const sym of ctx.corpus) {
        var k = sym.kind;
        counts[k] = (counts[k] || 0) + 1;
    }
    for (var k in counts) {
        console.log(k + ": " + counts[k]);
    }
});
