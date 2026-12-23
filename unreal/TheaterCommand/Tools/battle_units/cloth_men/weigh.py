"""every level bound to his bones: two a point"""
import pickle,json; from ride import *; from man import Man
def main():
    m=Man('SOV'); m.d['clips'].update(json.load(open('gaits/soldier_SOV.gaits.json'))['clips']); GX,new,Wo=pickle.load(open('sov_fit.pkl','rb')); ride(m,new,Wo,say=False); low=pickle.load(open('sov_low.pkl','rb')); L={'A':new}
    for stem in low:
        for lv in 'BCD':
            ps=[e for e in low[stem] if e['level']==lv]
            if ps:
                for e in ps: e['name']=e['name'].split('#')[0]
                ride(m,ps,Wo,say=False); L[lv]=ps
    pickle.dump((GX,L,Wo),open('sov_levels.pkl','wb')); print({k:(sum(len(e['p2']) for e in v),sum(len(e['t2']) for e in v)) for k,v in L.items()})
main()
