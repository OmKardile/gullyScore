// Sanity check + massively broadened brute force for the 7 r-* classes.
const path = require("path");
const RNW = path.join(__dirname, "..", "GullyScoreRN", "node_modules",
  "react-native-web", "dist", "cjs", "exports", "StyleSheet");
const _hashMod = require(path.join(RNW, "compiler", "hash.js"));
const hash = typeof _hashMod === "function" ? _hashMod : _hashMod.default;
const { preprocess } = require(path.join(RNW, "preprocess.js"));
const compiler = require(path.join(RNW, "compiler", "index.js"));

// sanity: known ground truth — css-g5y9jx = hash('view' + json)
console.log("sanity hash('view'+...)=g5y9jx check via murmur:",
  hash("flexDirectionrow")); // just to observe

function classNamesFor(styleObj) {
  const processed = preprocess(styleObj, { shadow: true, textShadow: true });
  const [compiled] = compiler.atomic(processed);
  const out = [];
  for (const k of Object.keys(compiled)) {
    if (k.startsWith("$$")) continue;
    const v = compiled[k];
    if (typeof v === "string") out.push([k, v]);
    else if (Array.isArray(v)) v.forEach((c) => out.push([k, c]));
  }
  return out;
}
console.log("flexDirection row =>", classNamesFor({ flexDirection: "row" }));
console.log("alignItems center =>", classNamesFor({ alignItems: "center" }));
console.log("paddingHorizontal 16 =>", classNamesFor({ paddingHorizontal: 16 }));
console.log("justifyContent space-between =>", classNamesFor({ justifyContent: "space-between" }));

const TARGETS = new Set(["r-150rngu","r-18u37iz","r-1wbh5a2","r-lltvgl","r-buy8e9","r-agouwx","r-2eszeu"]);
const found = new Map();
function tryStyle(styleObj) {
  let pairs;
  try { pairs = classNamesFor(styleObj); } catch { return; }
  for (const [prop, cls] of pairs) {
    const bare = "r-" + cls.split("-").pop(); if (TARGETS.has(bare) && !found.has(bare)) {
      found.set(bare, `${prop}: ${JSON.stringify(styleObj[prop])}  (origKeys=${Object.keys(styleObj).join(",")})`);
    }
  }
}

const PROPS = ["alignContent","alignItems","alignSelf","aspectRatio","backgroundColor","borderBottomColor","borderBottomWidth","borderColor","borderRadius","borderTopLeftRadius","borderTopRightRadius","borderBottomLeftRadius","borderBottomRightRadius","borderTopColor","borderTopWidth","borderWidth","bottom","color","columnGap","direction","display","flex","flexBasis","flexDirection","flexGrow","flexShrink","flexWrap","fontFamily","fontSize","fontStyle","fontWeight","gap","height","justifyContent","left","letterSpacing","lineHeight","margin","marginBottom","marginLeft","marginRight","marginTop","marginHorizontal","marginVertical","maxHeight","maxWidth","minHeight","minWidth","opacity","overflow","overflowX","overflowY","padding","paddingBottom","paddingHorizontal","paddingLeft","paddingRight","paddingTop","paddingVertical","position","right","rowGap","textAlign","textDecorationLine","textTransform","top","transform","width","zIndex","userSelect","whiteSpace","pointerEvents","objectFit","textAlignVertical","textShadowColor","textShadowRadius","flexEnd","textShadowOffset"];

const NUMS = new Set();
for (let i = 0; i <= 1280; i++) NUMS.add(i);
[0.25,0.5,0.75,1.25,1.5,1.75,2.25,2.5,3.5,4.5,5.5,6.5,7.5,8.5,9.5,10.5,11.5,12.5,13.5,14.5,15.5,16.5,17.5,18.5,19.5,20.5,21.5,22.5,23.5,24.5,25.5,26.5,27.5,28.5,29.5,30.5,31.5,32.5,33.5,34.5,35.5,36.5,37.5,38.5,39.5,40.5,44.5,45.5,49.5,50.5,54.5,55.5,59.5,60.5,-0.1,-0.2,-0.25,-0.3,-0.4,-0.5,-1,-2,-3,-4,-5,-6,-8,-10,-12,-16,-20,-24,-28,-32,-40,-48,-56,-64,99,999,1000,10000,100000].forEach(n=>NUMS.add(n));

const COLORS = ["#F6F3EC","#FBF9F4","#FFFFFF","#14161A","rgba(20,22,26,0.10)","rgba(20,22,26,0.20)","#B4232A","#965E00","#0E1B2E","#121214","#18191C","#1F2024","#F2EFE8","rgba(242,239,232,0.12)","rgba(242,239,232,0.24)","#E0454C","#FBBF24","rgba(0,0,0,0.5)","rgba(0,0,0,0.35)","rgba(0,0,0,0.25)","#1F7A43","#D97706","#4F46E5","#0891B2","#000000","transparent","black","white","red","green","blue","inherit"];
const STRS = ["flex-start","flex-end","center","space-between","space-around","space-evenly","stretch","baseline","row","row-reverse","column","column-reverse","wrap","wrap-reverse","nowrap","visible","hidden","scroll","auto","absolute","relative","fixed","static","solid","dashed","dotted","uppercase","lowercase","capitalize","none","underline","line-through","underline line-through","left","right","justify","start","end","pointer","default","text","contain","cover","fill","scale-down","100%","99%","98%","95%","92%","90%","88%","85%","80%","78%","75%","72%","70%","68%","65%","62%","60%","58%","55%","52%","50%","48%","45%","42%","40%","38%","35%","32%","30%","28%","25%","22%","20%","18%","16%","15%","14%","12%","11%","10%","9%","8%","7%","6%","5%","4%","3%","2%","1.5%","1%","0.5%","0%","min-content","max-content","fit-content","Baloo2","Nunito","monospace","sans-serif","serif"];
const TRANSFORMS = [
  [{ scale: 0.98 }], [{ scale: 1 }], [{ scale: 1.1 }], [{ scale: 1.05 }], [{ scale: 0.95 }],
  [{ translateY: -2 }], [{ translateY: 2 }], [{ translateX: -2 }], [{ translateX: 2 }],
  [{ scale: 0.98 }, { translateY: 1 }], [{ rotate: "45deg" }], [{ rotate: "-45deg" }],
  [{ rotate: "90deg" }], [{ perspective: 1000 }], [{ skewX: "45deg" }],
];

let count = 0;
for (const prop of PROPS) {
  for (const n of NUMS) { tryStyle({ [prop]: n }); count++; }
  for (const s of STRS) { tryStyle({ [prop]: s }); count++; }
  for (const c of COLORS) { tryStyle({ [prop]: c }); count++; }
}
for (const t of TRANSFORMS) { tryStyle({ transform: t }); tryStyle({ transform: t }); }
// font weights as strings
for (const w of ["100","200","300","400","500","600","700","800","900","bold","normal"]) {
  tryStyle({ fontWeight: w }); tryStyle({ fontWeight: Number(w) });
}
console.log("tried", count, "single-declaration styles");
console.log("=== DECODED ===");
for (const t of TARGETS) console.log(t, "=>", found.get(t) || "NOT FOUND");
