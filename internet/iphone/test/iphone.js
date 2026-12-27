// what differs on the iPhone: videos are black in pictures of the page, and MediaSource has another name
(function(){
 function st(){if(document.getElementById('nkBlack')||!document.documentElement)return;var s=document.createElement('style');s.id='nkBlack';s.textContent='video{filter:brightness(0)!important}';document.documentElement.append(s)} st();setInterval(st,50);
 if(window.MediaSource){var M=window.MediaSource;window.ManagedMediaSource=class ManagedMediaSource extends M{constructor(){super();window.__mms=1}};delete window.MediaSource;delete window.SourceBuffer}
 if(/blacklist/.test(location.search)||/blacklist/.test(window.name)){var d=CanvasRenderingContext2D.prototype.drawImage;CanvasRenderingContext2D.prototype.drawImage=function(i){if(i instanceof HTMLVideoElement&&/m3u8/.test(i.src)){return}return d.apply(this,arguments)};window.createImageBitmap=undefined;window.VideoFrame=undefined}
 HTMLVideoElement.prototype.webkitEnterFullscreen=function(){window.__native=1};
})()
