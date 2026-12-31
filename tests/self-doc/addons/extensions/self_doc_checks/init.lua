-- Entry of the self-documentation checks. A directory extension lets the
-- transforms share `helpers.lua`: `require` searches this directory first.

require("type_names")
require("function_names")
require("export_markers")
require("member_order")
require("overloads_together")
