const math = require('mathjs')
const stats = require('jstat')
const memory = {Ans: 0}
const format = value => math.format(value, {precision: 12})
const requireInput = (ok, message) => { if (!ok) throw Error(message) }
const functions = new Set(('sin cos tan asin acos atan atan2 sinh cosh tanh asinh acosh atanh sqrt cbrt nthRoot abs sign exp log log10 log2 ln round floor ceil fix mod gcd lcm factorial permutations combinations gamma erf real re im arg conj complex polar fraction det inv transpose trace dot cross norm lusolve mean median mode std variance min max sum prod quantileSeq corr base bin oct hex bitAnd bitOr bitXor bitNot leftShift rightArithShift rightLogShift normalPDF normalCDF invNormal binPDF binCDF poisPDF poisCDF dice coins roots regression dms').split(' '))
function roots(coeffs) {
  coeffs = coeffs.valueOf()
  const n = coeffs.length - 1
  requireInput(n >= 1 && n <= 4 && coeffs[0] !== 0, 'Enter 2–5 coefficients, highest degree first')
  requireInput(coeffs.every(Number.isFinite),'Use finite real coefficients')
  if (n < 4) return math.polynomialRoot(...coeffs.slice().reverse())
  // Depress the quartic, then factor it into two real quadratics.
  const [a,b,c,d]=coeffs.slice(1).map(v=>v/coeffs[0])
  const p=b-3*a*a/8, q=c-a*b/2+a**3/8, r=d-a*c/4+a*a*b/16-3*a**4/256
  let solutions
  if(q===0) {
    solutions=math.polynomialRoot(r,p,1).flatMap(z=>[math.sqrt(z),math.unaryMinus(math.sqrt(z))])
  } else {
    const t=Math.max(...math.polynomialRoot(-q*q,p*p-4*r,2*p,1)
      .filter(z=>Math.abs(math.im(z))<1e-8).map(z=>math.re(z)))
    requireInput(t>0,'Cannot resolve quartic at this precision')
    const u=Math.sqrt(t)
    solutions=[...math.polynomialRoot((p+t-q/u)/2,u,1),...math.polynomialRoot((p+t+q/u)/2,-u,1)]
  }
  return solutions.map(x=>math.subtract(x,a/4))
}
function evaluate({mode, input, angle='DEG', display='Auto'}) {
  requireInput(input.length > 0 && input.length <= 512, 'Enter up to 512 characters')
  const scale = angle === 'DEG' ? Math.PI/180 : angle === 'GRAD' ? Math.PI/200 : 1
  const scope = {...memory, ln:math.log, real:math.re, roots,
    polar:(r,t)=>math.complex({r,phi:t*scale}), arg:z=>math.arg(z)/scale,
    regression:(xs,ys,degree=1)=>{
      xs=xs.valueOf()
      ys=ys.valueOf()
      requireInput([1,2].includes(degree) && xs.length===ys.length && xs.length>degree,'Use paired datasets and degree 1 or 2')
      const design=xs.map(x=>degree===1?[1,x]:[1,x,x*x])
      const t=math.transpose(design)
      return math.lusolve(math.multiply(t,design),math.multiply(t,ys)).flat()
    },
    dms:x=>{
      const seconds=Math.round(Math.abs(x)*3600*1e6)/1e6
      return (x<0?'-':'')+Math.floor(seconds/3600)+'° '+Math.floor(seconds/60)%60+'′ '+format(seconds%60)+'″'
    },
    normalPDF: stats.normal.pdf, normalCDF: stats.normal.cdf, invNormal:stats.normal.inv,
    binPDF: stats.binomial.pdf, binCDF:stats.binomial.cdf,
    poisPDF: stats.poisson.pdf, poisCDF:stats.poisson.cdf,
    dice:n=>roll(n,6), coins:n=>roll(n,2).map(x=>x-1)}
  for (const fn of ['sin','cos','tan']) {
    scope[fn]=x=>math[fn](math.multiply(x,scale))
    scope['a'+fn]=x=>math.divide(math['a'+fn](x),scale)
  }
  scope.atan2=(y,x)=>Math.atan2(y,x)/scale
  function roll(n,sides) {
    requireInput(Number.isInteger(n) && n>0 && n<=200,'Choose 1–200 trials')
    return Array.from({length:n},()=>1+Math.floor(Math.random()*sides))
  }
  function compile(text) {
    const node=math.parse(text.trim())
    node.traverse(part=>{
      requireInput(['SymbolNode','OperatorNode','ConstantNode','FunctionNode','ParenthesisNode','ArrayNode','RelationalNode'].includes(part.type),'Unsupported syntax')
      if (part.isFunctionNode) requireInput(part.fn.isSymbolNode && functions.has(part.name),'Unknown function: '+part.name)
      if (part.isConstantNode) requireInput(typeof part.value==='number','Use numeric values')
    })
    const code=node.compile()
    return x=>code.evaluate(x===undefined ? scope : {...scope,x})
  }
  const read=s=>compile(s)()
  const parts=input.replaceAll('π','pi').replaceAll('×','*').replaceAll('÷','/').replaceAll('−','-').split(';')
  let text=parts[0].trim()
  if (mode==='Table') {
    const f=compile(text), [a,b,step]=parts.slice(1).map(read)
    requireInput(Number.isFinite((b-a)/step) && (b-a)/step>=0 && (b-a)/step<=199,'Use expression; start; end; step (200 rows max)')
    return Array.from({length:1+Math.floor((b-a)/step+1e-10)},(_,i)=>{
      const x=a+i*step
      return format(x)+'   →   '+format(f(x))
    }).join('\n')
  }
  if (mode==='Equation' && text.includes('=')) {
    const [l,r]=text.split('=')
    const f=compile('('+l+')-('+r+')')
    let x=parts.length>1?read(parts[1]):1
    for(let i=0;i<80;i++){
      const y=f(x)
      if(Math.abs(y)<1e-10) { memory.Ans=x; return 'x ≈ '+format(x) }
      const h=1e-6*Math.max(1,Math.abs(x))
      x-=2*h*y/(f(x+h)-f(x-h))
      if(!Number.isFinite(x)) break
    }
    throw Error('No convergence. Try a different starting point.')
  }
  if (mode==='Inequality') {
    const coeffs=text.split(',').map(read)
    const op=parts[1]?.trim()
    requireInput(['>','<','>=','<='].includes(op),'Use coefficients; >, <, >= or <=')
    const r=roots(coeffs).filter(v=>Math.abs(math.im(v))<1e-7).map(v=>math.re(v)).sort((a,b)=>a-b)
    const bounds=[-Infinity,...r.filter((x,i)=>!i||x-r[i-1]>1e-7),Infinity]
    const intervals=[]
    for(let i=1;i<bounds.length;i++){
      const a=bounds[i-1], b=bounds[i]
      const x=!isFinite(a)?(isFinite(b)?b-1:0):!isFinite(b)?a+1:(a+b)/2
      if((coeffs.reduce((p,c)=>p*x+c,0)>0)===(op[0]==='>')) intervals.push('('+format(a)+', '+format(b)+')')
      if(op.length===2 && isFinite(b)) intervals.push('{'+format(b)+'}')
    }
    return intervals.join(' ∪ ') || '∅'
  }
  if (mode==='Calculate' && parts.length>1) {
    requireInput(parts.length<=3,'Use f(x); point or f(x); start; end')
    const f=compile(text), a=read(parts[1])
    let result
    if(parts.length===2) {
      const h=1e-5*Math.max(1,Math.abs(a))
      result=(f(a+h)-f(a-h))/(2*h)
    } else {
      const b=read(parts[2]), h=(b-a)/1000
      result=f(a)+f(b)
      for(let i=1;i<1000;i++) result+=(i%2?4:2)*f(a+i*h)
      result*=h/3
    }
    memory.Ans=result
    return format(result)
  }
  if(mode==='Spreadsheet') {
    const cells={}
    const results=parts.map(line=>{
      const pair=/^\s*([A-E](?:[1-9]|[1-3]\d|4[0-5]))\s*=(.+)$/.exec(line)
      requireInput(pair,'Use A1=2; B1=A1*3')
      scope[pair[1]]=cells[pair[1]]=read(pair[2])
      return pair[1]+'   '+format(cells[pair[1]])
    })
    Object.assign(memory,cells)
    return results.join('\n')
  }
  requireInput(parts.length===1,'Unexpected semicolon')
  const assignment=/^([A-FMxyz])\s*=(?!=)(.*)$/.exec(text)
  if(assignment) text=assignment[2]
  const result=compile(text)()
  requireInput(typeof result!=='function' && result!==undefined,'Enter a complete expression')
  memory.Ans=result
  if(assignment) memory[assignment[1]]=result
  if(mode==='Base-N' && Number.isSafeInteger(result))
    return [2,8,10,16].map((b,i)=>['BIN','OCT','DEC','HEX'][i]+'   '+result.toString(b).toUpperCase()).join('\n')
  if(typeof result==='number' && isFinite(result)){
    if(display==='Fraction') return math.fraction(result).toFraction()
    if(display==='Scientific') return result.toExponential(9)
    if(display==='Engineering') return math.format(result,{notation:'engineering',precision:10})
  }
  return typeof result === "string" ? result : format(result)
}
module.exports=evaluate
if(require.main===module) require('readline').createInterface({input:process.stdin}).on('line',line=>{
  try { console.log(JSON.stringify({result:evaluate(JSON.parse(line))})) }
  catch(e) { console.log(JSON.stringify({error:e.message})) }
})
