const fs=require('node:fs'),vm=require('node:vm'),assert=require('node:assert/strict');
const src=fs.readFileSync(__dirname+'/../SmartHomeS3/WebUi.h','utf8');
const script=src.match(/<script>([\s\S]*?)<\/script>/)[1];
const elements=new Map();
function mockElement(data={}) {
  return {textContent:'',disabled:false,hidden:true,...data,addEventListener(event,handler){this['on'+event]=handler;}};
}
const get=id=>{if(!elements.has(id))elements.set(id,mockElement());return elements.get(id)};
const buttons=['light:on','light:off','light:auto','door:open','door:auto'].map(s=>{let [device,value]=s.split(':');return mockElement({dataset:{device,value}})});
let state={hardware:false,camera:false,ip:'192.168.4.1',ldrRaw:null,ldrDarkLevel:0,ldrPin:42,lightConfirmMs:5000,lightConfirming:false,lightPendingDark:false,lightRemainingMs:0,temp:null,distance:null,light:false,lightManual:false,sky:'Chưa xác định',fan:false,fanManual:false,door:false,doorManual:false,gasRaw:null,gasState:'Chưa hiệu chỉnh'};
let fail=false,posts=[];
const context=vm.createContext({document:{getElementById:get,querySelectorAll:()=>buttons},URLSearchParams,Date,AbortController,setTimeout,clearTimeout,setInterval:()=>{},alert:m=>{throw Error(m)},fetch:async(url,opts)=>{
  if(fail)throw Error('offline');
  if(url==='/api/control'){posts.push(opts);return {ok:true}}
  return {ok:true,json:async()=>state};
}});
(async()=>{
  vm.runInContext(script,context);await new Promise(resolve=>setImmediate(resolve));await vm.runInContext('refresh()',context);
  assert(buttons.every(b=>b.disabled));assert.match(get('notice').textContent,/chưa kích hoạt/i);
  state={...state,hardware:true,camera:true,ldrRaw:1,sky:'Tối',temp:33,distance:15,light:true,lightManual:true};
  await vm.runInContext('refresh()',context);
  assert.equal(get('lightReading').textContent,'Tối (đã xác nhận)');assert.match(get('lightMode').textContent,/Ưu tiên thủ công/);
  assert.equal(get('ldrInstant').textContent,'SÁNG • DO=1');assert.equal(get('ldrInstant').className,'sensor-badge day');
  assert.match(get('ldrMapping').textContent,/GPIO42/);
  state={...state,lightConfirming:true,lightRemainingMs:3500,lightPendingDark:false};
  await vm.runInContext('refresh()',context);assert.equal(get('lightProgress').value,1500);assert.match(get('lightCountdown').textContent,/còn 3.5 giây/);
  state={...state,ldrRaw:0,lightPendingDark:true};await vm.runInContext('refresh()',context);
  assert.equal(get('ldrInstant').textContent,'TỐI • DO=0');assert.equal(get('ldrInstant').className,'sensor-badge night');
  assert(buttons.every(b=>!b.disabled));assert.equal(get('snap').disabled,false);
  assert(src.includes('<h2>Nhiệt độ</h2>'));assert(!src.includes('data-device="fan"'));
  assert.equal(get('temp').textContent,'33.0');assert.match(get('tempStatus').textContent,/Đang nhận dữ liệu/);
  await buttons[1].onclick();assert.equal(posts[0].method,'POST');
  assert.equal(posts[0].body.toString(),'device=light&value=off');
  get('snap').onclick();assert.equal(get('photo').hidden,false);assert.match(get('photo').src,/^\/capture\?t=/);
  fail=true;await vm.runInContext('refresh()',context);
  assert.match(get('error').textContent,/Không cập nhật được dữ liệu/);assert(buttons.every(b=>b.disabled));
  console.log('PASS: UI syntax, hardware lock, raw vs confirmed LDR, level mapping, countdown/progress, manual mode, POST, camera, offline.');
})().catch(e=>{console.error(e);process.exitCode=1});
