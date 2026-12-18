/**
 * Decode the RNW atomic r-* class names reported by the user.
 *
 * css-g5y9jx = View base reset (classic, 'view' key) — every <View> has it.
 * The r-* classes fingerprint the inline style declarations:
 *   identifier = 'r-' + murmur2(prop + stringifyValueWithProperty(value, prop))
 *
 * We reuse RNW's own preprocess + atomic pipeline from node_modules so the
 * normalization (px units, rgba colors, fontWeight etc.) is exact.
 */
const path = require("path");
const RNW = path.join(
  __dirname,
  "..",
  "GullyScoreRN",
  "node_modules",
  "react-native-web",
  "dist",
  "cjs",
  "exports",
  "StyleSheet"
);
const { preprocess } = require(path.join(RNW, "preprocess.js"));
const compiler = require(path.join(RNW, "compiler", "index.js"));

const TARGETS = new Set([
  "r-150rngu",
  "r-18u37iz",
  "r-1wbh5a2",
  "r-lltvgl",
  "r-buy8e9",
  "r-agouwx",
  "r-2eszeu",
]);

// candidate props: every RN layout/style prop used in this app
const PROPS = [
  "alignContent","alignItems","alignSelf","aspectRatio","backfaceVisibility",
  "backgroundColor","borderBottomColor","borderBottomWidth","borderColor",
  "borderRadius","borderTopLeftRadius","borderTopRightRadius",
  "borderBottomLeftRadius","borderBottomRightRadius","borderTopColor",
  "borderTopWidth","borderWidth","bottom","boxShadow","color","columnGap","direction",
  "display","flex","flexBasis","flexDirection","flexGrow","flexShrink","flexWrap",
  "fontFamily","fontSize","fontStyle","fontWeight","gap","height","justifyContent",
  "left","letterSpacing","lineHeight","margin","marginBottom","marginLeft",
  "marginRight","marginTop","marginHorizontal","marginVertical","maxHeight",
  "maxWidth","minHeight","minWidth","opacity","overflow","overflowX","overflowY",
  "padding","paddingBottom","paddingHorizontal","paddingLeft","paddingRight",
  "paddingTop","paddingVertical","position","right","rowGap","textAlign",
  "textDecorationLine","textTransform","top","transform","width","zIndex",
  "userSelect","whiteSpace","pointerEvents","textShadowColor","objectFit",
];

// candidate values: numbers (px and unitless), strings, theme colors
const NUMS = [];
for (let i = 0; i <= 40; i++) NUMS.push(i);
for (let i = 40; i <= 100; i += 2) NUMS.push(i);
[100, 110, 120, 128, 140, 150, 160, 180, 200, 220, 240, 250, 255, 256, 280, 300, 320, 360, 400, 440, 480, 500, 540, 560, 600, 620, 640, 720, 768, 800, 900, 1000, 1200].forEach((n) => NUMS.push(n));
NUMS.push(0.5, 1.5, 2.5, 3.5, 4.5, 5.5, 6.5, 7.5, 8.5, 10.5, 11.5, 12.5, 14.5, 15.5, 16.5, 17.5, 18.5, 19.5, 20.5, 24.5, -0.2, -1, -2, -4, -8, -12, -16, -20, 99, 999, 1e4);

const STR_VALS = [
  "flex-start","flex-end","center","space-between","space-around","stretch","baseline",
  "row","row-reverse","column","column-reverse","wrap","nowrap",
  "visible","hidden","scroll","auto",
  "absolute","relative",
  "solid","dashed",
  "uppercase","lowercase","capitalize","none","underline","line-through",
  "left","right","center",
  "pointer","default",
  "100%","90%","85%","80%","75%","70%","60%","50%","40%","30%","25%","20%","15%","12%","10%","8%","5%","2%","1%",
  "transparent",
  // theme colors (light)
  "#F6F3EC","#FBF9F4","#FFFFFF","#14161A","rgba(20,22,26,0.10)","rgba(20,22,26,0.20)","#B4232A","#965E00","#0E1B2E",
  // theme colors (dark)
  "#121214","#18191C","#1F2024","#F2EFE8","rgba(242,239,232,0.12)","rgba(242,239,232,0.24)","#E0454C","#FBBF24",
  "rgba(0,0,0,0.5)","rgba(0,0,0,0.35)","rgba(0,0,0,0.25)",
  // fonts
  "Baloo2","Nunito",
];

function classNamesFor(styleObj) {
  const processed = preprocess(styleObj, undefined);
  const [compiled] = compiler.atomic(processed);
  const out = [];
  for (const k of Object.keys(compiled)) {
    if (k === "$$css" || k === "$$css$localize") continue;
    const v = compiled[k];
    if (typeof v === "string") out.push([k, v]);
    else if (Array.isArray(v)) v.forEach((c) => out.push([k, c]));
  }
  return out;
}

const found = new Map();
function tryStyle(desc, styleObj) {
  let pairs;
  try {
    pairs = classNamesFor(styleObj);
  } catch (e) {
    return; // invalid prop/value combo — RNW would throw in dev validate too
  }
  for (const [prop, cls] of pairs) {
    if (TARGETS.has(cls) && !found.has(cls)) {
      found.set(cls, `${desc}: ${prop}: ${JSON.stringify(styleObj[prop])}`);
    }
  }
}

// 1) single declaration brute force
for (const prop of PROPS) {
  for (const n of NUMS) tryStyle(`num`, { [prop]: n });
  for (const s of STR_VALS) tryStyle(`str`, { [prop]: s });
  // strings with px
  for (const n of NUMS) { const v = `${n}px`; tryStyle("pxstr", { [prop]: v }); }
  // percent handled above
  // fontWeight numeric
}

// 2) some multi-declaration styles where a single prop only appears in
//    combination (BiDi etc.) — not needed for these classes, but try a few
// common composites that produce border shorthand etc.
const composites = [
  { borderWidth: 1 }, { borderWidth: 2 }, { borderTopWidth: 1 }, { borderBottomWidth: 1 },
  { borderRightWidth: 1 }, { borderLeftWidth: 1 },
  { padding: 16 }, { padding: 12 }, { padding: 10 }, { padding: 14 }, { padding: 8 },
  { borderRadius: 10 }, { borderRadius: 8 }, { borderRadius: 16 }, { borderRadius: 2 }, { borderRadius: 4 },
];
for (const c of composites) tryStyle("composite", c);

console.log("=== DECODED ===");
for (const t of TARGETS) {
  console.log(t, "=>", found.get(t) || "NOT FOUND (needs more candidates)");
}
