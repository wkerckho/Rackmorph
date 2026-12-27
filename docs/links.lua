-- Pandoc Lua filter for the PDF build.
--
-- In the repository the chapters link to each other as `[text](05-saturation.md#models)` so the links work on GitHub.
-- In the combined PDF all chapters are one document, so those links become internal anchors (`#models`).
-- Links to a whole chapter (no `#anchor`) are rewritten to the chapter's first heading id, which Pandoc derives from
-- the heading text; to keep that robust, link to an explicit `#anchor` where it matters.

function Link(el)
  local target = el.target
  if target:match("^%a+://") or target:match("^mailto:") then
    return nil -- external
  end
  local file, anchor = target:match("^([%w%._%-/]+%.md)#(.+)$")
  if file and anchor then
    el.target = "#" .. anchor
    return el
  end
  if target:match("%.md$") then
    -- Whole-chapter link: no anchor to point at, so keep the text and drop the link.
    return el.content
  end
  return nil
end
