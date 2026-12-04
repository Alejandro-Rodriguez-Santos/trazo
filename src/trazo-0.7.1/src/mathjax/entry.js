const {mathjax} = require('mathjax-full/js/mathjax.js');
const {TeX} = require('mathjax-full/js/input/tex.js');
const {SVG} = require('mathjax-full/js/output/svg.js');
const {liteAdaptor} = require('mathjax-full/js/adaptors/liteAdaptor.js');
const {RegisterHTMLHandler} = require('mathjax-full/js/handlers/html.js');
const {AllPackages} = require('mathjax-full/js/input/tex/AllPackages.js');
const adaptor = liteAdaptor();
RegisterHTMLHandler(adaptor);
const document = mathjax.document('', {InputJax:new TeX({packages:AllPackages.filter(p => !['autoload','require','html','noundefined'].includes(p)), maxBuffer:10000, maxMacros:1000}), OutputJax:new SVG({fontCache:'none'})});
exports.render = (source, display) => {
 const node = document.convert(source,{display,em:16,ex:8,containerWidth:600});
 const svg=adaptor.firstChild(node);
 return adaptor.outerHTML(svg);
};
