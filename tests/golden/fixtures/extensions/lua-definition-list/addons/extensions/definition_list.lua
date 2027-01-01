-- No command writes a definition list, so an extension makes one. The second
-- item has two paragraphs.

local function text(literal)
    return { kind = "text", literal = literal }
end

local function paragraph(literal)
    return { kind = "paragraph", children = { text(literal) } }
end

mrdocs.register_transform("definition-list", function(ctx)
    for _, sym in ipairs(ctx.corpus.symbols) do
        if sym.kind == "function" then
            sym.doc = {
                document = {
                    {
                        kind = "definition-list",
                        items = {
                            {
                                term = { children = { text("Markdown") } },
                                blocks = { paragraph("A markup language.") }
                            },
                            {
                                term = { children = { text("HTML") } },
                                blocks = {
                                    paragraph("A language for web pages."),
                                    paragraph("Browsers render it.")
                                }
                            }
                        }
                    }
                }
            }
        end
    end
end)
