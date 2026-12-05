/*
 * Projectcode.c
 *
 * Created: 09/11/2026 10.56.06
 * Author : Anushya
 */ 


#define F_CPU 16000000UL
#include <avr/io.h>
#include <avr/interrupt.h>
#include <util/delay.h>
#include <stdio.h>

#define LED_PIN      PD5
#define SOUND_PIN    PB2
#define SWITCH_PIN   PD2      // ON/OFF switch
#define BUTTON_PIN   PC6      // reset button
#define POT_CH       1

volatile uint8_t sendFlag = 0;
volatile int16_t freq_offset = 0;

volatile uint8_t system_on = 1;

// LED fade globals
volatile uint8_t led_val = 0;
volatile int8_t led_dir = 2;

// ----- UART -----

void UART_init(void){
	UBRR0H = 0;
	UBRR0L = 103;   // 9600 baud
	UCSR0B = (1<<TXEN0)|(1<<RXEN0)|(1<<RXCIE0);
	UCSR0C = (1<<UCSZ01)|(1<<UCSZ00);
}

void UART_sendChar(char c){
	while(!(UCSR0A & (1<<UDRE0)));
	UDR0 = c;
}

void UART_sendStr(const char *s){
	while(*s) UART_sendChar(*s++);
}

ISR(USART_RX_vect){
	char c = UDR0;

	if(c == '+')
	freq_offset += 10;
	else if(c == '-')
	freq_offset -= 10;
}

// ===== ADC =====

void ADC_init(void){
	ADMUX = (1<<REFS0);
	ADCSRA = (1<<ADEN)|(1<<ADPS2)|(1<<ADPS1)|(1<<ADPS0);
}

uint16_t ADC_read(uint8_t ch){
	ADMUX = (1<<REFS0) | (ch & 0x07);
	ADCSRA |= (1<<ADSC);

	while(ADCSRA & (1<<ADSC));

	return ADC;
}

// ===== LED PWM ========

void LED_init(void){
	DDRD |= (1<<LED_PIN);

	TCCR0A = (1<<COM0B1)|(1<<WGM00)|(1<<WGM01);
	TCCR0B = (1<<CS01)|(1<<CS00);

	TIMSK0 = (1<<TOIE0);
}

ISR(TIMER0_OVF_vect){
	if(!system_on){
		OCR0B = 0;       // keep LED OFF
		return;          // do NOT fade
	}
	   led_val += led_dir;

	   if(led_val == 0 || led_val == 255)
	   led_dir = -led_dir;

	   OCR0B = led_val;
   }
   // ===== Sounder =====

   void Sounder_init(void){
	   DDRB |= (1<<SOUND_PIN);

	   TCCR1A = (1<<COM1B0);
	   TCCR1B = (1<<WGM12)|(1<<CS11);
   }

   void Sounder_setFreq(uint16_t f){
	   if(f < 50)   f = 50;
	   if(f > 1000) f = 1000;

	   OCR1A = (F_CPU/(2UL*8UL*f)) - 1;
   }

   // ===== Timer2 for 2s display =====

   void Timer2_init(void){
	   TCCR2A = 0;
	   TCCR2B = (1<<CS22)|(1<<CS21)|(1<<CS20);

	   TIMSK2 = (1<<TOIE2);
   }

   volatile uint16_t tcount = 0;

   ISR(TIMER2_OVF_vect){
	   tcount++;

	   if(tcount >= 125){
		   tcount = 0;
		   sendFlag = 1;
	   }
   }
   // ================= MAIN =================

   int main(void){

	   UART_init();
	   ADC_init();
	   LED_init();
	   Sounder_init();
	   Timer2_init();

	   DDRC &= ~(1<<BUTTON_PIN);     // push button
	   PORTC |= (1<<BUTTON_PIN);

	   DDRD &= ~(1<<SWITCH_PIN);     // ON/OFF switch
	   PORTD |= (1<<SWITCH_PIN);

	   sei();

	   UART_sendStr("System starting...\r\n");

	   uint16_t pot, freq;

	   while(1){

		   // ======= ON/OFF SWITCH =======
		   if(!(PIND & (1<<SWITCH_PIN))){   // switch pressed ? OFF

			   if(system_on){
				   UART_sendStr("System OFF...\r\n");
			   }

			   system_on = 0;

			   // stop sound
			   TCCR1A &= ~(1<<COM1B0);
			   OCR0B = 0;   // LED truly OFF
			    // wait for release
			    while(!(PIND & (1<<SWITCH_PIN)));

			    // resume
			    UART_sendStr("System resumed.\r\n");
			    system_on = 1;
			    TCCR1A |= (1<<COM1B0);
		    }
			 // ===== RESET BUTTON =====
			 if(!(PINC & (1<<BUTTON_PIN))){
				 freq_offset = 0;
				 UART_sendStr("Reset button pressed.\r\n");

				 while(!(PINC & (1<<BUTTON_PIN)));
			 }

			 // ===== POT -> FREQUENCY =====
			 pot = ADC_read(POT_CH);

			 uint16_t pot_freq = 50 + ((uint32_t)pot * 950 / 1023);

			 int32_t new_freq = pot_freq + freq_offset;

			 if(new_freq < 50)
			 new_freq = 50;

			 if(new_freq > 1000)
			 new_freq = 1000;

			 freq = new_freq;

			 Sounder_setFreq(freq);

			 // display every 2 seconds
			 if(sendFlag){
				 sendFlag = 0;

				 char buf[40];
				 sprintf(buf, "Frequency is %u Hz\r\n", freq);

				 UART_sendStr(buf);
			 }

			 _delay_ms(20);
		 }
	 }


