const CACHE_NAME = 'cancela-iot-base-v1';
self.addEventListener('install', event => { event.waitUntil(caches.open(CACHE_NAME).then(cache => cache.addAll(['./','./index.html','./css/style.css','./js/app.js']))); });
self.addEventListener('fetch', event => { event.respondWith(caches.match(event.request).then(cached => cached || fetch(event.request))); });
