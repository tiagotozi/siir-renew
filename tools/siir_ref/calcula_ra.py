import numpy as np

def getRa(dia, mes, latitude):
    dia_juliano = getDiaJuliano(dia, mes)
    
    ra = 37.6 * getDistanciaRelativa(dia_juliano) * ((np.pi / 180. * getHn(latitude, dia_juliano) * np.sin(np.deg2rad(latitude)) * np.sin(np.deg2rad(getDeclinacaoSolar(dia_juliano)))) + (np.cos(np.deg2rad(latitude)) * np.cos(np.deg2rad(getDeclinacaoSolar(dia_juliano))) * np.sin(np.deg2rad(getHn(latitude, dia_juliano)))))
    
    return ra



def getDiaJuliano(dia, mes):
    dia_juliano = int(((mes - 1)*30.4) + dia)
    return dia_juliano


def getDistanciaRelativa(dia_juliano):
    distanciaRelativa = 1.0 + (0.033 * np.cos(np.deg2rad(dia_juliano * 360.0 / 365.0)))
    return distanciaRelativa


def getDeclinacaoSolar(dia_juliano):
    declinacaoSolar = 23.45 * np.sin(np.deg2rad((360.0 / 365.0) * (284.0 + dia_juliano)))
    return declinacaoSolar


def getHn(latitude, dia_juliano):
    hn = np.rad2deg(np.arccos((-np.tan(np.deg2rad(latitude))) * (np.tan(np.deg2rad(getDeclinacaoSolar(dia_juliano))))))
    return hn
