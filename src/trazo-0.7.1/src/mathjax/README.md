# Offline formula renderer

`tex-svg.js` bundles MathJax 3.2.2 (Apache-2.0) and its TeX font paths.
Source: https://github.com/mathjax/MathJax-src/tree/3.2.2
Full license: `LICENSE`. The bundled mhchem parser is Apache-2.0 too;
its copyright notice is retained in the generated JavaScript.

The runtime uses one QJSEngine per Backend and QtSvg. No browser, Node.js,
network, external TeX executable or font downloads are needed at runtime.

To reproduce the committed bundle in this directory (Node.js required only
for this developer step):

```
npm ci --ignore-scripts --no-audit --no-fund
node_modules/.bin/esbuild entry.js --bundle --platform=browser --format=iife --target=es2015 --global-name=TrazoMath --outfile=tex-svg.js --minify
rm -rf node_modules
```

`autoload`, `require` and HTML extension commands are excluded. Unknown
commands produce a MathJax error, allowing Qt to preserve the source formula.
