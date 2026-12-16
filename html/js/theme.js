// Apply the saved palette before layout, including when opened from disk.
(() => {
  const key='paper.theme';
  function apply(light) {
    document.documentElement.dataset.theme=light?'light':'dark';
    document.querySelector('meta[name="theme-color"]').content=light?'#ffffff':'#000000';
    const button=document.getElementById('theme');
    if(button) {
      button.title=light?'Switch to black theme':'Switch to white theme';
      button.setAttribute('aria-label',button.title);
    }
  }
  let light=false;
  try { light=localStorage.getItem(key)==='light'; } catch {}
  apply(light);
  document.addEventListener('DOMContentLoaded',()=>{
    apply(light);
    document.getElementById('theme').onclick=()=>{
      light=!light;
      apply(light);
      try { localStorage.setItem(key,document.documentElement.dataset.theme); } catch {}
    };
  });
  window.addEventListener('storage',e=>{
    if(e.key===key) { light=e.newValue==='light'; apply(light); }
  });
})();
