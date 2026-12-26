export function revealLocation(root=document, location=window.location) {
  const reveal=()=>{
    let id;
    try{id=decodeURIComponent(location.hash.slice(1));}catch{return;}
    if(id==='radio-tools'){
      const destination=new URL('captures.html',location.href);
      destination.search=location.search;
      // Board selection can redirect during this same startup task. The capture
      // bookmark takes precedence after that synchronous initialization finishes.
      queueMicrotask(()=>location.replace(destination.href));
      return;
    }
    if(id==='detector'){
      id='install';
      window.history.replaceState(window.history.state,'','#install');
    }
    const target=id&&root.getElementById(id);
    if(!target)return;
    for(let parent=target.parentElement;parent;parent=parent.parentElement){
      if(parent.tagName==='DETAILS')parent.open=true;
    }
    target.scrollIntoView({block:'start'});
  };
  window.addEventListener('hashchange',reveal);
  if(root.readyState==='loading')root.addEventListener('DOMContentLoaded',reveal,{once:true});else reveal();
}
