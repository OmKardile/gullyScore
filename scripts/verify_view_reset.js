// Verify: is css-g5y9jx the RNW View base reset class?
// classic(style, 'view') -> 'css-' + hash('view' + JSON.stringify(style))
const path = require("path");
const fs = require("fs");
const RNW = path.join(
  __dirname, "..", "GullyScoreRN", "node_modules", "react-native-web",
  "dist", "cjs", "exports", "StyleSheet"
);
const _hashMod = require(path.join(RNW, "compiler", "hash.js"));
const hash = typeof _hashMod === "function" ? _hashMod : _hashMod.default;

// Extract the view$raw style object with balanced-brace parsing.
const viewSrc = fs.readFileSync(
  path.join(__dirname, "..", "GullyScoreRN", "node_modules", "react-native-web",
    "dist", "cjs", "exports", "View", "index.js"), "utf8");
function extractBalanced(src, startMarker) {
  const start = src.indexOf(startMarker);
  if (start < 0) return null;
  const ob = src.indexOf("{", start);
  let depth = 0, i = ob;
  while (i < src.length) {
    if (src[i] === "{") depth++;
    else if (src[i] === "}") { depth--; if (depth === 0) return src.slice(ob, i + 1); }
    i++;
  }
  return null;
}
const objSrc = extractBalanced(viewSrc, "view$raw:");
if (!objSrc) { console.log("view$raw not found"); process.exit(1); }
let viewRaw;
try { viewRaw = (0, eval)("(" + objSrc + ")"); } catch (e) {
  console.log("eval failed", e.message, "\n---\n", objSrc.slice(0, 400)); process.exit(1);
}
console.log("view reset keys:", Object.keys(viewRaw).length);
console.log("computed css class: css-" + hash("view" + JSON.stringify(viewRaw)));
console.log("target:             css-g5y9jx");

// Also compute Text and TextInput resets for completeness
const textSrc = fs.readFileSync(
  path.join(__dirname, "..", "GullyScoreRN", "node_modules", "react-native-web",
    "dist", "cjs", "exports", "Text", "index.js"), "utf8");
const tm = textSrc.match(/text\$raw:\s*(\{[\s\S]*?\n\})/);
if (tm) {
  let textRaw; try { textRaw = (0, eval)("(" + tm[1] + ")"); } catch {}
  if (textRaw) console.log("computed Text class: css-" + hash("text" + JSON.stringify(textRaw)));
}
