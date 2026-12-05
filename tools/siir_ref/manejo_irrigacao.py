import numpy as np

class ManejoIrrigacao:
    cta = 0
    cra = 0
    laa = 0
    ei = 0
    ia = 0
    
    def __init__(self, cc=0.0, pmp=0.0, ds=0.0, z=0.0, f=0.0, ei=0.0, ia=0.0, laa=0):
        self.cta = ((cc - pmp)/10)*ds*z
        self.cra = ((cc - pmp)/10)*ds*z*f
        if laa == 0:
            self.laa = self.cta
        self.ei = ei
        self.ia = ia

    def balancoHidrico(self, eto, kc, ppt):
        etc = self.calcula_etc(eto, kc)
        
        self.laa = self.laa - etc + ppt
        if(self.laa > self.cta):
            self.laa = self.cta
        if(self.laa < 0):
            self.laa = 0
        
        irrigacao_real_necessaria = self.cta - self.laa
        irrigar = False
        if(self.laa < self.cta - self.cra):
            irrigar = True
            self.laa = self.cta
        
        irrigacao_total_necessaria = irrigacao_real_necessaria / self.ei
        tempo_irrigacao = irrigacao_total_necessaria / self.ia
        return irrigar, irrigacao_real_necessaria, irrigacao_total_necessaria, tempo_irrigacao
    
    def calcula_etc(self, eto, kc):
        ks = np.log(self.laa + 1) / np.log(self.cta + 1)
        etc = eto * kc * ks
        return etc