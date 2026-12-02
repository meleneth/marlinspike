const mode = new URLSearchParams(location.search).get('mode') || 'vue';
const count = 10000;
const burst = 1000;
const frame = () => new Promise(resolve => requestAnimationFrame(resolve));
const settle = async () => { await frame(); await frame(); };
let step, counters = () => ({crossings: null, valueBytes: null});
if (mode === 'vue') {
    const {createApp, h, computed, nextTick, defineComponent} = await import('vue');
    const {createPinia, defineStore} = await import('pinia');
    const useStore = defineStore('dashboard', {
        state: () => ({ rows: Array.from({length:count}, (_,id)=>({id,value:id%100})),
            filtered:false, reversed:false, selected:-1 })
    });
    const pinia = createPinia();
    const store = useStore(pinia);
    const Row = defineComponent({
        props: ['row','hidden','selected'],
        setup(props) {
            const score = computed(()=>props.row.value*3+7);
            return ()=>h('div', {'data-id':props.row.id, hidden:props.hidden,
                class:props.selected?'selected':''}, [h('span', String(score.value))]);
        }
    });
    const app = createApp({
        setup() {
            const ordered = computed(()=>store.reversed ? [...store.rows].reverse() : store.rows);
            return ()=>ordered.value.map(row=>h(Row,{key:row.id,row,
                hidden:store.filtered && row.id%2===1,selected:store.selected===row.id}));
        }
    });
    app.use(pinia).mount('#rows');
    step = async (operation, sequence)=>{
        if(operation===0) for(let i=0;i<burst;i++) store.rows[(i*7+sequence*13)%count].value++;
        else if(operation===1) store.filtered=!store.filtered;
        else if(operation===2) store.reversed=!store.reversed;
        else store.selected=sequence%count;
        await nextTick();
    };
} else if (mode === 'direct' || mode === 'binary') {
    await new Promise((resolve,reject)=>{
        const script=document.createElement('script');
        script.src='./shootout.js'; script.onload=resolve; script.onerror=reject;
        document.head.appendChild(script);
    });
    const wasm=await window.createShootout();
    wasm._shootout_init(mode==='binary'?1:0);
    step=(operation,sequence)=>wasm._shootout_step(operation,sequence);
    counters=()=>({crossings:wasm._shootout_crossings(),valueBytes:wasm._shootout_bytes()});
} else throw new Error('unknown mode');
const values=Array.from({length:count},(_,id)=>id%100);
let filtered=false,reversed=false,selected=-1;
function verify(operation,sequence) {
    if(operation===0) for(let i=0;i<burst;i++) values[(i*7+sequence*13)%count]++;
    else if(operation===1) filtered=!filtered;
    else if(operation===2) reversed=!reversed;
    else if(operation===3) selected=sequence%count;
    const nodes=document.querySelector('#rows').children;
    if(nodes.length!==count) throw Error('row count mismatch');
    for(let i=0;i<count;i++) {
        const id=reversed?count-1-i:i, node=nodes[i];
        if(Number(node.dataset.id)!==id || node.textContent!==String(values[id]*3+7)
            || node.hidden!==(filtered && id%2===1)
            || node.classList.contains('selected')!==(selected===id))
            throw Error('DOM mismatch at '+i+' in '+mode);
    }
}
await settle();
verify(-1,0);
window.shootout = {
    startupMs:performance.now(),
    async measure(operation,sequence) {
        await settle();
        const start=performance.now();
        await step(operation,sequence);
        const commitMs=performance.now()-start;
        await settle();
        const frameMs=performance.now()-start;
        const metrics=counters();
        verify(operation,sequence);
        return {commitMs,frameMs,...metrics};
    }
};
