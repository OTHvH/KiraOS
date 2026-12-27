oninstall=function(){skipWaiting()};onactivate=function(e){e.waitUntil(clients.claim())};onmessage=function(e){e.ports[0].postMessage('ok')}
