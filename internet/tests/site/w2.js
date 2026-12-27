var a=new Worker('/w1.js');a.onmessage=function(e){postMessage(e.data)}
