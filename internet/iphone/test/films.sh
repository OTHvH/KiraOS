python3 /tmp/sn/test/serve.py 8098 /tmp/sn/media & S=$!
for p in ${@:-other list list.html?blacklist framed}; do case $p in *html*) u=$p;; *) u=$p.html;; esac
echo "== $p"; PAGE=http://127.0.0.1:8099/m/$u timeout 100 python3 /tmp/sn/test/t.py film > /tmp/sn/film.txt 2>&1; grep -E "marks|heard then|ERR" /tmp/sn/film.txt | cut -c1-90
grep -o "WAY.*" /tmp/sn/log.txt | uniq | head -12; grep "PAGE ERROR" -A3 /tmp/sn/log.txt | head -5; n=$(echo $p | tr -dc a-z); for i in 1 2 3 4; do cp /tmp/sn/shots/q$i.png /tmp/sn/shots/$n$i.png; done; done; kill $S
