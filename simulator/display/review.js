import {renderDisplay} from './browser.js';
const fixtures=await (await fetch('./fixtures.json')).json();
for(const fixture of fixtures){
 const section=document.createElement('section'),heading=document.createElement('h2');heading.textContent=fixture.name;section.append(heading);
 const pair=document.createElement('div');pair.className='pair';
 const ref=document.createElement('figure'),image=document.createElement('img');image.src='../../reference/md-display-01.png';ref.append(image);const caption=document.createElement('figcaption');caption.textContent='Supplied reference';ref.append(caption);
 const result=document.createElement('figure'),canvas=document.createElement('canvas');canvas.width=128;canvas.height=64;result.append(canvas);const info=document.createElement('figcaption');info.textContent='Shared renderer · 1,024 bytes · vertical-page packing';result.append(info);
 pair.append(ref,result);section.append(pair);document.querySelector('#cases').append(section);renderDisplay(fixture.state,[canvas]);
}
document.documentElement.dataset.ready='true';
