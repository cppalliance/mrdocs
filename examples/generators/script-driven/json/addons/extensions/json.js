mrdocs.register_generator("symbols-json", function(ctx) {
  const indent = ctx.params.indent || 0;
  ctx.output.write(
    "reference.json",
    JSON.stringify(
      [ctx.corpus.globalNamespace, ...ctx.corpus.symbols], null, indent));
});
