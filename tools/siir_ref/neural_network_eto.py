import numpy as np
from weights import weights


def activation_function_tanh(activation_value):
    return (np.exp(activation_value) - np.exp(-1* activation_value)) / (np.exp(activation_value) + np.exp(-1* activation_value))
    
    
def getETo(max_temp, min_temp, relative_humidity, extraterrestrial_radiation):
    #Standadize input data
    max_temp = (max_temp - 30.2432) / (21.3788**0.5)
    min_temp = (min_temp - 19.4784) / (19.8623**0.5)
    relative_humidity = (relative_humidity - 73.7135) / (195.1282**0.5)
    extraterrestrial_radiation = (extraterrestrial_radiation - 34.8822) / (29.0553**0.5)
    
    #Neural network implementation
    bias = -1.0  #Pesos foram obtidos de forma que esta constante seja (-1.0)
    inputs = np.array([bias, max_temp, min_temp, relative_humidity, extraterrestrial_radiation])
    
    exit = np.dot(weights[0], inputs)
    exit = activation_function_tanh(exit)
    exit = np.append(bias, exit)
    
    exit = np.dot(weights[1], exit)
    exit = activation_function_tanh(exit)
    exit = np.append(bias, exit)
    
    exit = np.dot(weights[2], exit)

    #Returning to original scale
    exit = (exit * 1.4589) + 4.0031

    return exit[0]